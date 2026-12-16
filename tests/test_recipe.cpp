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
    r.rois.push_back(text);

    RoiDef logo;
    logo.name = QStringLiteral("label_logo");
    logo.roi = QRect(50, 60, 300, 90);
    logo.type = QStringLiteral("logo");
    logo.templatePath = QStringLiteral("data/recipes/logo_template.png");
    logo.matchThreshold = 0.65;
    logo.enabled = false;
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

    const RoiDef& l = back.rois.at(1);
    CHECK(l.name == logo.name);
    CHECK(l.type == logo.type);
    CHECK(l.roi == logo.roi);
    CHECK(l.templatePath == logo.templatePath);
    CHECK(std::fabs(l.matchThreshold - logo.matchThreshold) < 1e-9);
    CHECK(l.enabled == false);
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
        }
    }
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

    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: Recipe passed all checks\n");
    return 0;
}
