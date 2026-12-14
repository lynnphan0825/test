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
