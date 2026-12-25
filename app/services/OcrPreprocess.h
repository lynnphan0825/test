#pragma once

#include <QImage>
#include <QString>
#include <QVector>

// Image preparation and text-line segmentation for the Tesseract line OCR
// pipeline. Pure Qt (QImage only) - ported from the Phase 1 Python bench
// (aoi_yolo_training/phase1_tesseract_eval.py) so the app needs no OpenCV.
//
// Pipeline ("best" variant):
//   gray -> flip polarity if recipe says so -> median blur (3x3 for a text
//   block, 5x5 for a single serial line) -> split the text block into lines by
//   horizontal projection -> scale each line to ~38 px cap height -> pad with
//   the line's own median gray -> one Tesseract line call per line.

QImage toGray8(const QImage& src);
// invert=true turns dark print on a light background into the light-on-dark
// polarity recipe fields expect (the same meaning as the recipe's "invert").
QImage normalizePolarity(const QImage& gray, bool invert);
QImage medianBlur(const QImage& gray, int kernel); // kernel 3 or 5

// Histogram percentile (0..100) with linear interpolation between ranks.
double histogramPercentile(const int hist[256], int total, double percentile);

struct TextLineBand {
    int y0 = 0; // first row of the line (inclusive)
    int y1 = 0; // last row + 1 (exclusive)
};

// Horizontal projection of a dark-on-light image: returns the rows that carry
// text ink, merging small gaps and dropping speckle bands with too little ink.
QVector<TextLineBand> detectLineBands(const QImage& darkOnLight,
                                      int mergeGapPx = 6,
                                      int minBandHeight = 8,
                                      double minTightFrac = 0.05);

// Scales a line band so its height is targetCapPx (area average when shrinking,
// bilinear when growing), then pads it by padPx with the band's median gray.
// White padding must NOT be used on a gray image: Tesseract's internal Otsu
// then picks a threshold above the background and reads garbage.
QImage fitLineImage(const QImage& band, int targetCapPx = 38, int padPx = 20);

// Pads with the image's median gray (used at native scale for serial ids).
QImage padWithMedian(const QImage& img, int padPx = 20);

// Whitelist for one expected line: the character CLASSES the line contains
// (A-Z, a-z, 0-9, the punctuation marks it prints), never only the letters
// that happen to be in the expected wording - so a misprint is still read as a
// wrong character (a mismatch) instead of being forced into the expected one.
// Falls back to fallback when expectedLine is empty.
QString whitelistForLine(const QString& expectedLine, const QString& fallback);

// Expected-line index for a band when the band count differs from expectedCount
// (vertical slot by centre row); returns -1 when the counts match and bands map
// positionally.
int expectedSlotForBand(int centerY, int imageHeight, int expectedCount, int bandCount);
