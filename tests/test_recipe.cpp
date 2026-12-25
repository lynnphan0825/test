#include "Recipe.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <cmath>
#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

static void testRoundTrip() {
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    if (!tmp.isValid()) return;

    Recipe r;
    r.productName = QStringLiteral("unit_test_product");
    r.frameSize = QSize(3280, 2188);
    r.frameCropPct = 60;

    RoiDef text;
    text.name = QStringLiteral("label_text");
    text.roi = QRect(100, 200, 640, 120);
    text.type = QStringLiteral("text");
    text.whitelist = QStringLiteral("ABC0123");
    text.psm = 6;
    text.invert = true;
    text.expected = QStringLiteral("EXPECTED");
    text.enabled = true;
    // Print geometry rules: the engine only checks them when the recipe carries
    // them, so a lossy save/load would silently downgrade the inspection.
    text.minMarginPx = 16;
    text.minInkRatio = 0.03;
    text.refInkRatio = 0.0858;
    text.refInkWidth = 650;
    text.faintInkFactor = 0.90;
    r.rois.push_back(text);

    RoiDef logo;
    logo.name = QStringLiteral("label_logo");
    logo.roi = QRect(50, 60, 300, 90);
    logo.type = QStringLiteral("logo");
    logo.templatePath = QStringLiteral("data/recipes/logo_template.png");
    logo.matchThreshold = 0.65;
    logo.enabled = false;
    logo.maxShiftPx = 30;
    logo.minInkRatio = 0.05;
    r.rois.push_back(logo);

    const QString path = tmp.filePath(QStringLiteral("unit_test_product.json"));
    QString err;
    CHECK(r.saveToJson(path, &err));
    CHECK(err.isEmpty());
    CHECK(QFile::exists(path));
    if (!QFile::exists(path)) return;

    QString loadErr;
    const Recipe back = Recipe::loadFromJson(path, &loadErr);
    CHECK(loadErr.isEmpty());
    CHECK(back.productName == r.productName);
    CHECK(back.frameSize == QSize(3280, 2188));
    CHECK(back.frameCropPct == 60);
    CHECK(back.rois.size() == 2);
    if (back.rois.size() != 2) return;

    const RoiDef& t = back.rois.at(0);
    CHECK(t.name == text.name);
    CHECK(t.type == text.type);
    CHECK(t.roi == text.roi);
    CHECK(t.whitelist == text.whitelist);
    CHECK(t.psm == text.psm);
    CHECK(t.invert == text.invert);
    CHECK(t.expected == text.expected);
    CHECK(t.enabled == true);
    // Print geometry keys must survive the round trip unchanged, and the ones the
    // field does not use must stay at their disabled default.
    CHECK(t.minMarginPx == 16);
    CHECK(std::fabs(t.minInkRatio - 0.03) < 1e-12);
    CHECK(t.maxShiftPx == 0);
    CHECK(std::fabs(t.refInkRatio - 0.0858) < 1e-12);
    CHECK(t.refInkWidth == 650);
    CHECK(std::fabs(t.faintInkFactor - 0.90) < 1e-12);

    const RoiDef& l = back.rois.at(1);
    CHECK(l.name == logo.name);
    CHECK(l.type == logo.type);
    CHECK(l.roi == logo.roi);
    CHECK(l.templatePath == logo.templatePath);
    CHECK(std::fabs(l.matchThreshold - logo.matchThreshold) < 1e-9);
    CHECK(l.enabled == false);
    CHECK(l.maxShiftPx == 30);
    CHECK(std::fabs(l.minInkRatio - 0.05) < 1e-12);
    CHECK(l.minMarginPx == 0);
}

static void testParrotRecipe(const QString& recipesDir) {
    const QString path = recipesDir + QStringLiteral("/parrot_x100.json");
    QString err;
    const Recipe r = Recipe::loadFromJson(path, &err);
    CHECK(err.isEmpty());
    CHECK(r.productName == QStringLiteral("Parrot_X100"));
    CHECK(r.rois.size() == 4);
    if (r.rois.size() != 4) return;

    // The recipe is tuned by hand in the Bounded page, so this test pins the four
    // fields the operator authored and the shape the engine consumes.
    const RoiDef& textBlock = r.rois.at(0);
    CHECK(textBlock.name == QStringLiteral("textBlock"));
    CHECK(textBlock.type == QStringLiteral("text"));

    const RoiDef& serialId = r.rois.at(1);
    CHECK(serialId.name == QStringLiteral("serialId"));
    CHECK(serialId.type == QStringLiteral("text"));

    const RoiDef& logo1 = r.rois.at(2);
    CHECK(logo1.name == QStringLiteral("logo_1"));
    CHECK(logo1.type == QStringLiteral("logo"));

    const RoiDef& logo2 = r.rois.at(3);
    CHECK(logo2.name == QStringLiteral("logo_2"));
    CHECK(logo2.type == QStringLiteral("logo"));

    for (const RoiDef& rd : r.rois) {
        CHECK(rd.enabled);
        CHECK(!rd.roi.isEmpty());
        CHECK(rd.roi.width() > 0 && rd.roi.height() > 0);
        if (rd.type == QStringLiteral("logo")) {
            CHECK(!rd.templatePath.isEmpty());
            CHECK(rd.matchThreshold > 0.0 && rd.matchThreshold <= 1.0);
            // Logo fields carry the print/placement rules in the recipe too.
            CHECK(rd.minInkRatio > 0.0);
            CHECK(rd.maxShiftPx > 0);
        }
    }

    // The rules the engine enforces live in the recipe; losing these keys would
    // silently downgrade the inspection to "readable text = pass".
    CHECK(textBlock.expectedText.size() == 5);
    CHECK(textBlock.expectedText.at(0) == QStringLiteral("BONX INC."));
    CHECK(textBlock.expectedText.at(1) == QStringLiteral("BN2-MBK1"));
    CHECK(textBlock.expectedText.at(4) == QStringLiteral("FCC ID : 2AJZGBN2"));
    CHECK(textBlock.ambiguousFix);
    // The printed line really ends with a full stop, so the recipe asks for it to be
    // compared instead of tolerated (see the user's sample print).
    CHECK(!textBlock.ignoreTrailingPunct);
    CHECK(serialId.format == QStringLiteral("^BN[A-Z0-9]{7}$"));
    CHECK(serialId.expectedText.isEmpty());
    // The serial geometry check only runs when the recipe asks for it.
    CHECK(serialId.minMarginPx > 0);
    CHECK(serialId.minInkRatio > 0.0);
}

static void testEmptyRecipe() {
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    if (!tmp.isValid()) return;

    Recipe r;
    r.productName = QStringLiteral("empty_product");
    const QString path = tmp.filePath(QStringLiteral("empty_product.json"));

    QString err;
    CHECK(r.saveToJson(path, &err));
    CHECK(err.isEmpty());

    QFile f(path);
    CHECK(f.open(QIODevice::ReadOnly));
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    CHECK(doc.isObject());
    const QJsonObject obj = doc.object();
    CHECK(!obj.contains(QStringLiteral("frame")));
    CHECK(obj.value(QStringLiteral("fields")).isArray());
    CHECK(obj.value(QStringLiteral("fields")).toArray().isEmpty());
}

// The geometry keys are only written when they are enabled, so a recipe that does
// not use them keeps its old shape - and a recipe that does use them round trips
// through the file without losing a value.
static void testGeometryKeysJson() {
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    if (!tmp.isValid()) return;

    Recipe r;
    r.productName = QStringLiteral("geometry_keys");

    RoiDef plain;
    plain.name = QStringLiteral("plain_field");
    plain.roi = QRect(10, 20, 100, 40);
    plain.type = QStringLiteral("text");
    r.rois.push_back(plain);

    RoiDef checked;
    checked.name = QStringLiteral("checked_field");
    checked.roi = QRect(200, 40, 720, 180);
    checked.type = QStringLiteral("text");
    checked.minMarginPx = 12;
    checked.minInkRatio = 0.075;
    checked.maxShiftPx = 24;
    r.rois.push_back(checked);

    const QString path = tmp.filePath(QStringLiteral("geometry_keys.json"));
    QString err;
    CHECK(r.saveToJson(path, &err));
    CHECK(err.isEmpty());

    QFile f(path);
    CHECK(f.open(QIODevice::ReadOnly));
    const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonArray fields = obj.value(QStringLiteral("fields")).toArray();
    CHECK(fields.size() == 2);
    if (fields.size() != 2) return;

    const QJsonObject plainJson = fields.at(0).toObject();
    CHECK(!plainJson.contains(QStringLiteral("minMarginPx")));
    CHECK(!plainJson.contains(QStringLiteral("minInkRatio")));
    CHECK(!plainJson.contains(QStringLiteral("maxShiftPx")));

    const QJsonObject checkedJson = fields.at(1).toObject();
    CHECK(checkedJson.value(QStringLiteral("minMarginPx")).toInt() == 12);
    CHECK(std::fabs(checkedJson.value(QStringLiteral("minInkRatio")).toDouble() - 0.075) < 1e-12);
    CHECK(checkedJson.value(QStringLiteral("maxShiftPx")).toInt() == 24);

    QString loadErr;
    const Recipe back = Recipe::loadFromJson(path, &loadErr);
    CHECK(loadErr.isEmpty());
    CHECK(back.rois.size() == 2);
    if (back.rois.size() != 2) return;
    CHECK(back.rois.at(0).minMarginPx == 0);
    CHECK(back.rois.at(0).minInkRatio == 0.0);
    CHECK(back.rois.at(0).maxShiftPx == 0);
    CHECK(back.rois.at(1).minMarginPx == 12);
    CHECK(std::fabs(back.rois.at(1).minInkRatio - 0.075) < 1e-12);
    CHECK(back.rois.at(1).maxShiftPx == 24);
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    const QString recipesDir = (argc > 1) ? QString::fromLocal8Bit(argv[1]) : QString();

    testRoundTrip();
    if (recipesDir.isEmpty()) {
        std::fprintf(stderr, "FAIL: recipes directory argument missing\n");
        ++fail;
    } else {
        testParrotRecipe(recipesDir);
    }
    testEmptyRecipe();
    testGeometryKeysJson();

    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: Recipe passed all checks\n");
    return 0;
}
