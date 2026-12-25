#include "InkRules.h"

#include <QCoreApplication>
#include <QImage>
#include <QRect>
#include <QStringList>
#include <QVector>

#include <cmath>
#include <cstdio>

// Ink geometry rules are pure Qt Gui logic (QImage only): no camera, no OCR, no
// template file. Every fixture is built in memory so the expected margins are part
// of the test, not of a captured frame.
static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

namespace {

QImage makeImage(int w, int h, int bg) {
    QImage img(w, h, QImage::Format_Grayscale8);
    for (int y = 0; y < h; ++y) {
        uchar* line = img.scanLine(y);
        for (int x = 0; x < w; ++x) line[x] = static_cast<uchar>(bg);
    }
    return img;
}

// Fills a rect that is guaranteed to sit inside the image.
void fillRect(QImage& img, const QRect& r, int value) {
    for (int y = r.top(); y <= r.bottom(); ++y) {
        if (y < 0 || y >= img.height()) continue;
        uchar* line = img.scanLine(y);
        for (int x = r.left(); x <= r.right(); ++x) {
            if (x < 0 || x >= img.width()) continue;
            line[x] = static_cast<uchar>(value);
        }
    }
}

// White pill with a row of dark glyph bars; the only thing that changes between the
// centred / shifted fixtures is where the bars sit.
QImage makeSerialPill(int w, int h, int bg, int glyph, const QVector<int>& barXs,
                      int barWidth, int barY, int barHeight) {
    QImage img = makeImage(w, h, bg);
    for (int x : barXs) {
        fillRect(img, QRect(x, barY, barWidth, barHeight), glyph);
    }
    return img;
}

bool hasProblem(const QStringList& problems, const char* name) {
    return problems.contains(QString::fromLatin1(name));
}

void checkNear(const char* label, int actual, int expected, int tol = 2) {
    if (std::abs(actual - expected) > tol) {
        std::fprintf(stderr, "FAIL %s: %s actual=%d expected=%d (+-%d)\n",
                     __FILE__, label, actual, expected, tol);
        ++fail;
    }
}

void checkRatio(const char* label, double actual, double expected, double tol = 0.005) {
    if (std::fabs(actual - expected) > tol) {
        std::fprintf(stderr, "FAIL %s: %s actual=%.5f expected=%.5f (+-%f)\n",
                     __FILE__, label, actual, expected, tol);
        ++fail;
    }
}

// Glyphs centred on a pill that fills the whole ROI: nothing to report.
void testCentredGlyphs() {
    const QImage roi = makeSerialPill(200, 100, 200, 60, { 40, 70, 100, 130 }, 10, 30, 40);
    const SerialGeometry g = analyzeSerialGeometry(roi, 16, 0.03);
    std::fprintf(stderr,
                 "centred: patch=(%d,%d %dx%d) ink=(%d,%d %dx%d) L=%d R=%d T=%d B=%d "
                 "min=%d inkRatio=%.4f problems=[%s]\n",
                 g.patchRect.x(), g.patchRect.y(), g.patchRect.width(), g.patchRect.height(),
                 g.inkRect.x(), g.inkRect.y(), g.inkRect.width(), g.inkRect.height(),
                 g.marginL, g.marginR, g.marginT, g.marginB, g.minMargin, g.inkRatio,
                 qPrintable(g.problems.join(QStringLiteral(", "))));

    CHECK(g.problems.isEmpty());
    CHECK(g.patchFound);
    // The whole ROI is bright, so the ROI itself is the patch.
    CHECK(g.patchRect == roi.rect());
    checkNear("centred ink.x", g.inkRect.x(), 41);
    checkNear("centred ink.y", g.inkRect.y(), 31);
    checkNear("centred ink.w", g.inkRect.width(), 98);
    checkNear("centred ink.h", g.inkRect.height(), 38);
    checkNear("centred marginL", g.marginL, 41);
    checkNear("centred marginR", g.marginR, 61);
    checkNear("centred marginT", g.marginT, 31);
    checkNear("centred marginB", g.marginB, 31);
    checkNear("centred minMargin", g.minMargin, 31);
    checkRatio("centred inkRatio", g.inkRatio, 0.0608);
}

// Same print, pushed right until the last glyph is 5 px from the patch edge.
void testShiftedGlyphs() {
    const QImage roi = makeSerialPill(200, 100, 200, 60, { 150, 162, 174, 186 }, 10, 30, 40);
    const SerialGeometry g = analyzeSerialGeometry(roi, 16, 0.0);
    std::fprintf(stderr, "shifted: L=%d R=%d T=%d B=%d min=%d problems=[%s]\n",
                 g.marginL, g.marginR, g.marginT, g.marginB, g.minMargin,
                 qPrintable(g.problems.join(QStringLiteral(", "))));

    checkNear("shifted marginR", g.marginR, 5);
    CHECK(g.minMargin < 16);
    CHECK(hasProblem(g.problems, "SERIAL_OFFSET"));
    CHECK(!hasProblem(g.problems, "SERIAL_NOT_PRINTED"));
}

// White pill, no print at all.
void testBlankPill() {
    const QImage roi = makeImage(200, 100, 200);
    const SerialGeometry g = analyzeSerialGeometry(roi, 16, 0.03);
    std::fprintf(stderr, "blank: inkRatio=%.4f patchFound=%d problems=[%s]\n",
                 g.inkRatio, int(g.patchFound),
                 qPrintable(g.problems.join(QStringLiteral(", "))));

    CHECK(hasProblem(g.problems, "SERIAL_NOT_PRINTED"));
    CHECK(!g.patchFound);
    CHECK(g.inkRatio == 0.0);
    CHECK(g.inkRect.isEmpty());
}

// The ROI is exactly the pill: there is no bright border to detect, so the margins
// have to be measured against the ROI itself. The glyphs are deliberately far left.
void testMarginsRelativeToRoi() {
    const QImage roi = makeSerialPill(240, 120, 200, 60, { 10, 22, 34 }, 10, 40, 40);
    const SerialGeometry g = analyzeSerialGeometry(roi, 0, 0.0);
    std::fprintf(stderr, "roi-relative: patch=(%d,%d %dx%d) L=%d R=%d T=%d B=%d min=%d\n",
                 g.patchRect.x(), g.patchRect.y(), g.patchRect.width(), g.patchRect.height(),
                 g.marginL, g.marginR, g.marginT, g.marginB, g.minMargin);

    CHECK(g.problems.isEmpty());
    CHECK(g.patchRect == roi.rect());
    checkNear("roi-rel marginL", g.marginL, 11);
    checkNear("roi-rel marginR", g.marginR, 197);
    checkNear("roi-rel marginT", g.marginT, 41);
    checkNear("roi-rel marginB", g.marginB, 41);
    checkRatio("roi-rel inkRatio", g.inkRatio, 0.0317);
}

// brightRatio must split the image in the middle when half of it is bright.
void testBrightRatioHalf() {
    QImage img = makeImage(100, 100, 20);
    fillRect(img, QRect(0, 0, 50, 100), 200);
    const double r = brightRatio(img);
    std::fprintf(stderr, "brightRatio half: %.4f\n", r);
    checkRatio("brightRatio half", r, 0.5, 0.02);

    // All dark / all bright are degenerate but must not crash or divide by zero.
    CHECK(brightRatio(makeImage(40, 40, 0)) <= 1.0);
    CHECK(brightRatio(makeImage(40, 40, 255)) <= 1.0);
    CHECK(brightRatio(QImage()) == 0.0);
}

// Faint / partly missing print: fewer glyphs and closer to the edge. With reference
// values measured on a good sample it must be reported as SERIAL_PARTIAL (fix the
// printer), not SERIAL_OFFSET (fix the fixture); without references the legacy
// behaviour stays.
void testFaintPrintIsPartial() {
    const QImage good = makeSerialPill(200, 100, 200, 60, { 40, 70, 100, 130 }, 10, 30, 40);
    const SerialGeometry ref = analyzeSerialGeometry(good, 16, 0.03);
    const QImage faint = makeSerialPill(200, 100, 200, 60, { 10, 40 }, 10, 30, 40);
    const SerialGeometry g =
        analyzeSerialGeometry(faint, 16, 0.03, ref.inkRatio, ref.inkRect.width());
    std::fprintf(stderr,
                 "faint: inkRatio=%.4f (ref %.4f) inkW=%d (ref %d) min=%d problems=[%s]\n",
                 g.inkRatio, ref.inkRatio, g.inkRect.width(), ref.inkRect.width(), g.minMargin,
                 qPrintable(g.problems.join(QStringLiteral(","))));

    CHECK(hasProblem(g.problems, "SERIAL_PARTIAL"));
    CHECK(!hasProblem(g.problems, "SERIAL_OFFSET"));
    CHECK(g.inkRatio < ref.inkRatio);
    CHECK(g.inkRect.width() < ref.inkRect.width());

    const SerialGeometry legacy = analyzeSerialGeometry(faint, 16, 0.03);
    CHECK(!hasProblem(legacy.problems, "SERIAL_PARTIAL"));
    CHECK(hasProblem(legacy.problems, "SERIAL_OFFSET"));
}

// Multi-line text block ink gate (TEXT_FAINT / TEXT_NOT_PRINTED): the ink only
// counts inside the detected text bands, and a block with less ink than
// faintInkFactor * refInkRatio is reported even when the OCR reads every line.
QImage makeTextBlock(int barHeight, int barWidth = 180) {
    QImage img = makeImage(200, 120, 200);
    fillRect(img, QRect(10, 10, barWidth, barHeight), 60);
    fillRect(img, QRect(10, 40, barWidth, barHeight), 60);
    fillRect(img, QRect(10, 70, barWidth, barHeight), 60);
    return img;
}

void testTextBlockInkGate() {
    const QImage good = makeTextBlock(10);
    const QVector<TextLineBand> goodBands = detectLineBands(good);
    CHECK(goodBands.size() == 3);

    const TextBlockInk ref = analyzeTextBlockInk(good, goodBands, 0.03, 0.0, 0.0);
    std::fprintf(stderr, "textBlock ink gate: good inkRatio=%.4f bands=%d problems=[%s]\n",
                 ref.inkRatio, ref.bandCount, qPrintable(ref.problems.join(QStringLiteral(","))));
    CHECK(ref.bandCount == 3);
    CHECK(ref.inkRatio > 0.6);
    CHECK(ref.problems.isEmpty());

    // Good block stays below the faint limit (factor 0.90 of its own ratio).
    const TextBlockInk goodGate =
        analyzeTextBlockInk(good, goodBands, 0.03, ref.inkRatio, 0.90);
    CHECK(goodGate.problems.isEmpty());

    // Faint block: same lines but about half the ink width (a thin/faint
    // print) -> clearly less ink -> TEXT_FAINT.
    const QImage faint = makeTextBlock(10, 100);
    const QVector<TextLineBand> faintBands = detectLineBands(faint);
    CHECK(!faintBands.isEmpty());
    const TextBlockInk faintInk =
        analyzeTextBlockInk(faint, faintBands, 0.03, ref.inkRatio, 0.90);
    std::fprintf(stderr,
                 "textBlock ink gate: faint inkRatio=%.4f (ref %.4f, limit %.4f) problems=[%s]\n",
                 faintInk.inkRatio, ref.inkRatio, 0.9 * ref.inkRatio,
                 qPrintable(faintInk.problems.join(QStringLiteral(","))));
    CHECK(faintInk.inkRatio < ref.inkRatio);
    CHECK(faintInk.inkRatio < 0.90 * ref.inkRatio);
    CHECK(faintInk.problems.join(QStringLiteral(" | ")).contains(QStringLiteral("TEXT_FAINT")));
    CHECK(!hasProblem(faintInk.problems, "TEXT_NOT_PRINTED"));

    // Factor 0 or no reference disables the faint gate.
    const TextBlockInk noGate =
        analyzeTextBlockInk(faint, faintBands, 0.03, ref.inkRatio, 0.0);
    CHECK(noGate.problems.isEmpty());
    const TextBlockInk noRef =
        analyzeTextBlockInk(faint, faintBands, 0.03, 0.0, 0.90);
    CHECK(noRef.problems.isEmpty());

    // No text bands at all (blank block) -> TEXT_NOT_PRINTED.
    const TextBlockInk blank = analyzeTextBlockInk(makeImage(200, 120, 200), {}, 0.03, ref.inkRatio, 0.90);
    CHECK(hasProblem(blank.problems, "TEXT_NOT_PRINTED"));

    // Empty margins around the bands do not dilute the ratio: the same bars on
    // a taller background report the same inkRatio.
    QImage tall = makeImage(200, 240, 200);
    fillRect(tall, QRect(10, 100, 180, 10), 60);
    fillRect(tall, QRect(10, 130, 180, 10), 60);
    fillRect(tall, QRect(10, 160, 180, 10), 60);
    const QVector<TextLineBand> tallBands = detectLineBands(tall);
    CHECK(tallBands.size() == 3);
    const TextBlockInk tallInk = analyzeTextBlockInk(tall, tallBands, 0.03, 0.0, 0.0);
    CHECK(std::fabs(tallInk.inkRatio - ref.inkRatio) < 0.05);
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    testCentredGlyphs();
    testShiftedGlyphs();
    testBlankPill();
    testMarginsRelativeToRoi();
    testBrightRatioHalf();
    testFaintPrintIsPartial();
    testTextBlockInkGate();

    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: InkRules passed all checks\n");
    return 0;
}
