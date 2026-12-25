#include "Recipe.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "AppLogger.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>


namespace {

QStringList recipeDirCandidates() {
    const QString appDir = QCoreApplication::applicationDirPath();
    return {
        appDir + QStringLiteral("/data/recipes"),
        appDir + QStringLiteral("/../data/recipes"),
        QStringLiteral("data/recipes"),
    };
}

}

Recipe Recipe::loadFromJson(const QString& path, QString* error) {
    Recipe r;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open recipe: %1").arg(path);
        return r;
    }
    QJsonParseError pe;
    const auto doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError) {
        if (error) *error = QStringLiteral("Parse error: %1").arg(pe.errorString());
        return r;
    }
    const auto obj = doc.object();
    r.productName = obj.value(QStringLiteral("productName")).toString();

    // Optional "frame" block: absent in older recipes, which keeps frameSize invalid
    // and frameCropPct at 0.
    const auto frame = obj.value(QStringLiteral("frame")).toObject();
    const int frameW = frame.value(QStringLiteral("w")).toInt(0);
    const int frameH = frame.value(QStringLiteral("h")).toInt(0);
    if (frameW > 0 && frameH > 0) {
        r.frameSize = QSize(frameW, frameH);
    }
    r.frameCropPct = frame.value(QStringLiteral("cropPct")).toInt(0);

    const auto arr = obj.value(QStringLiteral("fields")).toArray();
    for (const auto& v : arr) {
        const auto fo = v.toObject();
        RoiDef rd;
        rd.name         = fo.value(QStringLiteral("name")).toString();
        rd.type         = fo.value(QStringLiteral("type")).toString(QStringLiteral("text"));
        rd.whitelist    = fo.value(QStringLiteral("whitelist")).toString();
        rd.psm          = fo.value(QStringLiteral("psm")).toInt(7);
        rd.invert        = fo.value(QStringLiteral("invert")).toBool(false);
        rd.templatePath = fo.value(QStringLiteral("templatePath")).toString();
        rd.matchThreshold = fo.value(QStringLiteral("matchThreshold")).toDouble(0.85);
        rd.enabled      = fo.value(QStringLiteral("enabled")).toBool(true);
        rd.expected     = fo.value(QStringLiteral("expected")).toString();
        const auto expectedLines = fo.value(QStringLiteral("expectedText")).toArray();
        for (const auto& line : expectedLines) {
            rd.expectedText << line.toString();
        }
        rd.format       = fo.value(QStringLiteral("format")).toString();
        rd.ambiguousFix = fo.value(QStringLiteral("ambiguousFix")).toBool(true);
        rd.ignoreTrailingPunct =
            fo.value(QStringLiteral("ignoreTrailingPunct")).toBool(true);
        // Print geometry rules: absent in older recipes, which disables them.
        rd.minMarginPx  = fo.value(QStringLiteral("minMarginPx")).toInt(0);
        rd.minInkRatio  = fo.value(QStringLiteral("minInkRatio")).toDouble(0.0);
        rd.maxShiftPx   = fo.value(QStringLiteral("maxShiftPx")).toInt(0);
        rd.refInkRatio  = fo.value(QStringLiteral("refInkRatio")).toDouble(0.0);
        rd.refInkWidth  = fo.value(QStringLiteral("refInkWidth")).toInt(0);
        rd.faintInkFactor = fo.value(QStringLiteral("faintInkFactor")).toDouble(0.0);
        const auto roi = fo.value(QStringLiteral("roi")).toObject();
        rd.roi = QRect(
            roi.value(QStringLiteral("x")).toInt(0),
            roi.value(QStringLiteral("y")).toInt(0),
            roi.value(QStringLiteral("w")).toInt(0),
            roi.value(QStringLiteral("h")).toInt(0));
        r.rois.push_back(rd);
    }
    return r;
}

Recipe makeDefaultRecipe() {
    Recipe r;
    r.productName = QStringLiteral("default");
    return r;
}

namespace {

// Writes bytes to target, creating the parent directory first. Returns false and
// fills error on failure.
bool writeRecipeBytes(const QString& target, const QByteArray& bytes, QString* error) {
    const QString parent = QFileInfo(target).absolutePath();
    if (!parent.isEmpty() && !QDir().mkpath(parent)) {
        if (error) *error = QStringLiteral("cannot create directory %1").arg(parent);
        return false;
    }
    QFile f(target);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = f.errorString();
        return false;
    }
    const qint64 written = f.write(bytes);
    if (written != bytes.size()) {
        if (error) *error = f.errorString();
        f.close();
        return false;
    }
    return f.flush();
}

}  // namespace

bool Recipe::saveToJson(const QString& path, QString* error) const {
    QJsonObject obj;
    obj.insert(QStringLiteral("productName"), productName);

    if (frameSize.isValid()) {
        QJsonObject frame;
        frame.insert(QStringLiteral("w"), frameSize.width());
        frame.insert(QStringLiteral("h"), frameSize.height());
        frame.insert(QStringLiteral("cropPct"), frameCropPct);
        obj.insert(QStringLiteral("frame"), frame);
    }

    QJsonArray fields;
    for (const auto& rd : rois) {
        QJsonObject fo;
        fo.insert(QStringLiteral("name"), rd.name);
        fo.insert(QStringLiteral("type"), rd.type);
        fo.insert(QStringLiteral("enabled"), rd.enabled);

        QJsonObject roi;
        roi.insert(QStringLiteral("x"), rd.roi.x());
        roi.insert(QStringLiteral("y"), rd.roi.y());
        roi.insert(QStringLiteral("w"), rd.roi.width());
        roi.insert(QStringLiteral("h"), rd.roi.height());
        fo.insert(QStringLiteral("roi"), roi);

        if (!rd.whitelist.isEmpty()) {
            fo.insert(QStringLiteral("whitelist"), rd.whitelist);
        }
        fo.insert(QStringLiteral("psm"), rd.psm);
        fo.insert(QStringLiteral("invert"), rd.invert);
        fo.insert(QStringLiteral("matchThreshold"), rd.matchThreshold);
        // Only written when enabled, so untouched recipes keep their shape.
        if (rd.minMarginPx != 0) {
            fo.insert(QStringLiteral("minMarginPx"), rd.minMarginPx);
        }
        if (rd.minInkRatio != 0.0) {
            fo.insert(QStringLiteral("minInkRatio"), rd.minInkRatio);
        }
        if (rd.maxShiftPx != 0) {
            fo.insert(QStringLiteral("maxShiftPx"), rd.maxShiftPx);
        }
        if (rd.refInkRatio != 0.0) {
            fo.insert(QStringLiteral("refInkRatio"), rd.refInkRatio);
        }
        if (rd.refInkWidth != 0) {
            fo.insert(QStringLiteral("refInkWidth"), rd.refInkWidth);
        }
        if (rd.faintInkFactor != 0.0) {
            fo.insert(QStringLiteral("faintInkFactor"), rd.faintInkFactor);
        }
        if (!rd.expected.isEmpty()) {
            fo.insert(QStringLiteral("expected"), rd.expected);
        }
        if (!rd.expectedText.isEmpty()) {
            QJsonArray lines;
            for (const QString& line : rd.expectedText) lines.push_back(line);
            fo.insert(QStringLiteral("expectedText"), lines);
            fo.insert(QStringLiteral("ambiguousFix"), rd.ambiguousFix);
            fo.insert(QStringLiteral("ignoreTrailingPunct"), rd.ignoreTrailingPunct);
        }
        if (!rd.format.isEmpty()) {
            fo.insert(QStringLiteral("format"), rd.format);
            if (rd.expectedText.isEmpty()) {
                fo.insert(QStringLiteral("ignoreTrailingPunct"), rd.ignoreTrailingPunct);
            }
        }
        if (!rd.templatePath.isEmpty()) {
            fo.insert(QStringLiteral("templatePath"), rd.templatePath);
        }
        fields.push_back(fo);
    }
    obj.insert(QStringLiteral("fields"), fields);

    const QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Indented);

    QString writeErr;
    if (!writeRecipeBytes(path, bytes, &writeErr)) {
        if (error) *error = QStringLiteral("%1: %2").arg(path, writeErr);
        AppLogger::instance().error(QStringLiteral("Recipe save failed: %1 (%2)").arg(path, writeErr));
        return false;
    }
    AppLogger::instance().info(QStringLiteral("Recipe saved: %1").arg(path));

    // InspectionRunner only reads the deployed recipes directory, so mirror the
    // same bytes there. A failing mirror never fails the save.
    const QString mirrorDir = recipesDir();
    if (!mirrorDir.isEmpty()) {
        const QString mirrorPath = mirrorDir + QLatin1Char('/') + QFileInfo(path).fileName();
        if (QDir::cleanPath(mirrorPath) != QDir::cleanPath(path)) {
            QString mirrorErr;
            if (writeRecipeBytes(mirrorPath, bytes, &mirrorErr)) {
                AppLogger::instance().info(QStringLiteral("Recipe mirrored to: %1").arg(mirrorPath));
            } else {
                AppLogger::instance().warn(QStringLiteral("Recipe mirror failed: %1 (%2)")
                                               .arg(mirrorPath, mirrorErr));
            }
        }
    }
    return true;
}

QString Recipe::recipesDir(QString* error) {
    for (const QString& dir : recipeDirCandidates()) {
        if (QDir(dir).exists()) return dir;
    }
    if (error) {
        *error = QStringLiteral("recipes directory not found (tried appDir/data/recipes, ../data/recipes, data/recipes)");
    }
    return {};
}

QString Recipe::recipesWriteDir() {
#ifdef AOI_DATA_SOURCE_DIR
    const QString sourceDir = QStringLiteral(AOI_DATA_SOURCE_DIR) + QStringLiteral("/recipes");
    if (QDir(sourceDir).exists()) return sourceDir;
#endif
    return recipesDir();
}


QStringList Recipe::listAvailableProducts(QString* error) {
    for (const QString& dir : recipeDirCandidates()) {
        QDir d(dir);
        if (!d.exists()) continue;

        QStringList stems;
        const QFileInfoList entries = d.entryInfoList(QStringList() << QStringLiteral("*.json"),
                                                       QDir::Files | QDir::Readable,
                                                       QDir::Name);
        for (const QFileInfo& fi : entries) {
            stems << fi.completeBaseName();
        }
        stems.sort();

        if (error && stems.isEmpty()) {
            *error = QStringLiteral("No recipes found in %1").arg(dir);
        }
        return stems;
    }

    if (error) *error = QStringLiteral("recipes directory not found (tried appDir/data/recipes, ../data/recipes, data/recipes)");
    return {};
}

namespace {

bool rectFitsFrame(const QRect& rect, const QSize& frame) {
    return rect.width() > 0 && rect.height() > 0
        && rect.x() >= 0 && rect.y() >= 0
        && rect.x() + rect.width() <= frame.width()
        && rect.y() + rect.height() <= frame.height();
}

} // namespace

QRect translateRectToFrame(const QSize& refFrame, const QSize& actualFrame, const QRect& rect) {
    if (refFrame.width() <= 0 || refFrame.height() <= 0
        || actualFrame.width() <= 0 || actualFrame.height() <= 0
        || refFrame == actualFrame) {
        return rect;
    }
    const int dx = (actualFrame.width() - refFrame.width()) / 2;
    const int dy = (actualFrame.height() - refFrame.height()) / 2;
    return rect.translated(dx, dy);
}

QStringList translateRoisToFrame(const QSize& refFrame, const QSize& actualFrame,
                                 QVector<RoiDef>& rois) {
    QStringList outside;
    const bool translate = refFrame.width() > 0 && refFrame.height() > 0
        && actualFrame.width() > 0 && actualFrame.height() > 0
        && refFrame != actualFrame;
    for (RoiDef& rd : rois) {
        if (translate) {
            rd.roi = translateRectToFrame(refFrame, actualFrame, rd.roi);
        }
        if (rd.enabled && !rectFitsFrame(rd.roi, actualFrame)) {
            outside << rd.name;
        }
    }
    return outside;
}
