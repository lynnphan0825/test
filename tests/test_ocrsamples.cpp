#include "IInspectionEngine.h"
#include "IOcrEngine.h"
#include "Recipe.h"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QString>
#include <QStringList>

#include <cstdio>

// End-to-end OCR pipeline on the 4 bundled sample frames (file source):
//   ok.png    -> textBlock PASS, serialId PASS, overall PASS
//   NG_01.bmp -> textBlock FAIL (the FCC line loses "ID"/"J" on this print),
//                serialId FAIL (format), overall NG
//   NG_02.bmp -> textBlock FAIL (TEXT_FAINT + rule mismatch), serialId FAIL
//                (SERIAL_NOT_PRINTED), overall NG
//   NG_03.bmp -> textBlock FAIL (TEXT_FAINT + rule mismatch), serialId FAIL
//                (SERIAL_PARTIAL), overall NG
// productName / fccId are parsed from the raw OCR text: on NG boards the FCC "ID"
// token is unreadable (so fccId stays empty) and NG_02 reads the I/1 pair as
// "BN2-MBKI" - the values below are the measured OCR output, not the
// ground-truth label.
//
// Needs tesseract.exe (found by the same lookup the app uses: TESSERACT_EXE,
// PATH, ...). Without it the test reports SKIP and exits 0, so the file-source
// unit suite still runs on a machine that has no OCR engine installed.
static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

namespace {

const RoiResult* findRow(const InspectionResult& r, const QString& name) {
    for (const RoiResult& row : r.rois) {
        if (row.name == name) return &row;
    }
    return nullptr;
}

void dumpResult(const char* label, const InspectionResult& r) {
    std::fprintf(stderr, "== %s: valid=%d overall=%s elapsed=%lld ms\n",
                 label, r.valid ? 1 : 0, r.overallPass ? "PASS" : "NG",
                 static_cast<long long>(r.elapsedMs));
    for (const RoiResult& row : r.rois) {
        std::fprintf(stderr, "   %-12s %-5s pass=%d text=\"%s\" error=\"%s\"\n",
                     qPrintable(row.name), qPrintable(row.type), row.pass ? 1 : 0,
                     qPrintable(row.text), qPrintable(row.error));
    }
}

void runBoard(IInspectionEngine& engine, const QString& dataDir, const QString& product,
              const QString& relImage, const char* label, bool expectOverall,
              bool expectTextBlockPass, const char* expectTextBlockError,
              bool expectSerialPass, const char* expectSerialError,
              const QString& expectProduct, const QString& expectFcc) {
    const QString imagePath = dataDir + QLatin1Char('/') + relImage;
    QImage frame(imagePath);
    CHECK(!frame.isNull());
    if (frame.isNull()) return;

    QString err;
    const Recipe recipe = Recipe::loadFromJson(
        dataDir + QStringLiteral("/recipes/") + product + QStringLiteral(".json"), &err);
    CHECK(recipe.isValid());
    CHECK(err.isEmpty());
    if (!recipe.isValid()) return;

    const InspectionResult r = engine.inspect(frame, recipe.rois);
    dumpResult(label, r);

    CHECK(r.valid);
    CHECK(r.overallPass == expectOverall);

    const RoiResult* tb = findRow(r, QStringLiteral("textBlock"));
    CHECK(tb != nullptr);
    if (tb) {
        CHECK(tb->pass == expectTextBlockPass);
        if (expectTextBlockError && *expectTextBlockError) {
            CHECK(tb->error.contains(QString::fromLatin1(expectTextBlockError)));
        }
        // Carried into logs/ink_calibration.csv.
        CHECK(tb->inkRatio > 0.0);
    }
    const RoiResult* serial = findRow(r, QStringLiteral("serialId"));
    CHECK(serial != nullptr);
    if (serial) {
        CHECK(serial->pass == expectSerialPass);
        if (expectSerialError && *expectSerialError) {
            CHECK(serial->error.contains(QString::fromLatin1(expectSerialError)));
        }
        // Serial geometry measurement for the calibration CSV (0 width on a
        // blank serial, hence >= 0 rather than > 0).
        CHECK(serial->inkRatio >= 0.0);
        CHECK(serial->inkWidth >= 0);
    }
    const RoiResult* productRow = findRow(r, QStringLiteral("productName"));
    CHECK(productRow != nullptr);
    if (productRow) CHECK(productRow->text == expectProduct);
    const RoiResult* fccRow = findRow(r, QStringLiteral("fccId"));
    CHECK(fccRow != nullptr);
    if (fccRow) CHECK(fccRow->text == expectFcc);
}

} // namespace

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    if (argc < 2) {
        std::fprintf(stderr, "usage: test_ocrsamples <data dir>\n");
        return 2;
    }
    const QString dataDir = QString::fromLocal8Bit(argv[1]);
    // Recipe template paths ("data/recipes/logo_1.png") are relative to the
    // project root; run from the parent of the data directory so logos resolve.
    QDir::setCurrent(QFileInfo(dataDir).absolutePath());

    // Same lookup the app uses; nullptr means tesseract.exe is not installed.
    const std::unique_ptr<IOcrEngine> probe = createOcrEngine();
    if (!probe) {
        std::fprintf(stderr, "SKIP: tesseract.exe not found (set TESSERACT_EXE to run this test)\n");
        return 0;
    }

    const std::unique_ptr<IInspectionEngine> engine = createInspectionEngine();
    const QString product = QStringLiteral("parrot_x100");

    runBoard(*engine, dataDir, product, QStringLiteral("samples/ok/ok.png"),
             "ok.png", true, true, "",
             true, "",
             QStringLiteral("BN2-MBK1"), QStringLiteral("2AJZGBN2"));

    runBoard(*engine, dataDir, product, QStringLiteral("samples/ng/NG_01.bmp"),
             "NG_01.bmp", false, false, "text rule",
             false, "text rule",
             QStringLiteral("BN2-MBK1"), QString());

    runBoard(*engine, dataDir, product, QStringLiteral("samples/ng/NG_02.bmp"),
             "NG_02.bmp", false, false, "TEXT_FAINT",
             false, "SERIAL_NOT_PRINTED",
             QStringLiteral("BN2-MBKI"), QString());

    runBoard(*engine, dataDir, product, QStringLiteral("samples/ng/NG_03.bmp"),
             "NG_03.bmp", false, false, "TEXT_FAINT",
             false, "SERIAL_PARTIAL",
             QStringLiteral("BN2-MBK1"), QString());

    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: OcrSamples passed all checks\n");
    return 0;
}
