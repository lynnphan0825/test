#include "OcrPreprocess.h"

#include <QCoreApplication>
#include <QImage>
#include <QString>

#include <cmath>
#include <cstdio>

// Pure Qt Gui image logic: no OCR, no camera, no files. Every fixture is built
// in memory so the expectations live in the test.
static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

namespace {

QImage makeGray(int w, int h, int bg) {
    QImage img(w, h, QImage::Format_Grayscale8);
    for (int y = 0; y < h; ++y) {
        uchar* line = img.scanLine(y);
        for (int x = 0; x < w; ++x) line[x] = static_cast<uchar>(bg);
    }
    return img;
}

void fillRect(QImage& img, int x0, int y0, int w, int h, int value) {
    for (int y = y0; y < y0 + h; ++y) {
        if (y < 0 || y >= img.height()) continue;
        uchar* line = img.scanLine(y);
        for (int x = x0; x < x0 + w; ++x) {
            if (x < 0 || x >= img.width()) continue;
            line[x] = static_cast<uchar>(value);
        }
    }
}

void testPolarity() {
    QImage img(2, 1, QImage::Format_Grayscale8);
    img.scanLine(0)[0] = 10;
    img.scanLine(0)[1] = 200;
    const QImage same = normalizePolarity(img, false);
    CHECK(same.constScanLine(0)[0] == 10);
    CHECK(same.constScanLine(0)[1] == 200);
    const QImage flipped = normalizePolarity(img, true);
    CHECK(flipped.constScanLine(0)[0] == 245);
    CHECK(flipped.constScanLine(0)[1] == 55);
}

void testMedianBlurRemovesSpeck() {
    QImage img = makeGray(5, 5, 200);
    img.scanLine(2)[2] = 0; // single speck
    const QImage m3 = medianBlur(img, 3);
    CHECK(m3.constScanLine(2)[2] == 200); // speck removed

    QImage line = makeGray(9, 9, 200);
    fillRect(line, 4, 2, 2, 5, 40); // 2 px stroke (a 1 px stroke is noise to the median)
    const QImage kept = medianBlur(line, 3);
    CHECK(kept.constScanLine(4)[4] == 40);
    CHECK(kept.constScanLine(4)[5] == 40);
}

void testDetectLineBands() {
    QImage img = makeGray(120, 100, 200);
    fillRect(img, 10, 10, 100, 11, 60);
    fillRect(img, 10, 30, 100, 10, 60);
    fillRect(img, 10, 60, 100, 12, 60);
    fillRect(img, 10, 90, 100, 2, 60); // speckle band: too short -> dropped

    const QVector<TextLineBand> bands = detectLineBands(img);
    CHECK(bands.size() == 3);
    if (bands.size() == 3) {
        CHECK(std::abs(bands[0].y0 - 10) <= 1);
        CHECK(std::abs(bands[0].y1 - 21) <= 1);
        CHECK(std::abs(bands[1].y0 - 30) <= 1);
        CHECK(std::abs(bands[2].y0 - 60) <= 1);
        CHECK(bands[2].y1 - bands[2].y0 >= 11);
    }
    // A flat background (no ink) has no bands at all.
    CHECK(detectLineBands(makeGray(60, 40, 180)).isEmpty());
}

void testFitLineAndPad() {
    QImage band = makeGray(100, 20, 200);
    fillRect(band, 0, 0, 100, 20, 150);
    const QImage fitted = fitLineImage(band, 38, 20);
    // 100x20 -> scale 1.9 -> 190x38, padded by 20 on each side.
    CHECK(fitted.width() == 230);
    CHECK(fitted.height() == 78);
    CHECK(fitted.constScanLine(0)[0] == 150); // pad uses the band's median, not white
    CHECK(fitted.constScanLine(40)[40] == 150);

    const QImage padded = padWithMedian(band, 20);
    CHECK(padded.width() == 140);
    CHECK(padded.height() == 60);
    CHECK(padded.constScanLine(5)[5] == 150); // median of the band fill

    // Shrinking uses an area average: a 200x40 image -> cap 38 (scale 0.95).
    QImage tall = makeGray(200, 40, 100);
    fillRect(tall, 0, 0, 200, 40, 220);
    const QImage shrunk = fitLineImage(tall, 38, 0);
    CHECK(shrunk.height() == 38);
    CHECK(shrunk.width() == 190);
    CHECK(shrunk.constScanLine(10)[10] == 220);
}

void testWhitelistForLine() {
    // Classes, never the exact letters of the expected line: 'Q' and 'Z' stay
    // allowed on a line that only prints "BN2-MBK1".
    const QString serialLine = whitelistForLine(QStringLiteral("BN2-MBK1"), QStringLiteral("fallback"));
    CHECK(serialLine.contains(QChar('Q')));
    CHECK(serialLine.contains(QChar('Z')));
    CHECK(serialLine.contains(QChar('0')));
    CHECK(serialLine.contains(QChar('-')));
    CHECK(serialLine.contains(QChar(' ')));
    CHECK(!serialLine.contains(QChar('a'))); // no lowercase on this line

    const QString mixed = whitelistForLine(QStringLiteral("Made in Vietnam"), QStringLiteral("fallback"));
    CHECK(mixed.contains(QChar('M')));
    CHECK(mixed.contains(QChar('a')));
    CHECK(!mixed.contains(QChar('5')));

    const QString upperDot = whitelistForLine(QStringLiteral("BONX INC."), QStringLiteral("fallback"));
    CHECK(upperDot.contains(QChar('.')));
    CHECK(!upperDot.contains(QChar('5')));
    CHECK(!upperDot.contains(QChar('a')));

    CHECK(whitelistForLine(QString(), QStringLiteral("fallback")) == QStringLiteral("fallback"));
}

void testExpectedSlotForBand() {
    CHECK(expectedSlotForBand(50, 100, 5, 5) == -1); // same count: positional
    CHECK(expectedSlotForBand(5, 100, 5, 2) == 0);
    CHECK(expectedSlotForBand(50, 100, 5, 3) == 2);
    CHECK(expectedSlotForBand(99, 100, 5, 3) == 4);
    CHECK(expectedSlotForBand(50, 100, 0, 3) == -1);
}

} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    testPolarity();
    testMedianBlurRemovesSpeck();
    testDetectLineBands();
    testFitLineAndPad();
    testWhitelistForLine();
    testExpectedSlotForBand();

    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: OcrPreprocess passed all checks\n");
    return 0;
}
