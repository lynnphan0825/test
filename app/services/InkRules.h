#pragma once

#include <QRect>
#include <QImage>
#include <QStringList>

#include "OcrPreprocess.h"

// Geometric print checks that need no OCR and no third-party library: they only
// look at how much ink a field carries and how far that ink sits from the edge of
// the white patch (pill) it is printed on.
//
// Both checks are recipe driven (RoiDef::minMarginPx / minInkRatio). A zero value
// disables the check, so recipes without the keys keep the legacy behaviour.
struct SerialGeometry {
    bool patchFound = false;   // true: a bright patch was detected inside the ROI
    QRect patchRect;           // ROI-relative
    QRect inkRect;             // ROI-relative
    int marginL = 0, marginR = 0, marginT = 0, marginB = 0;
    int minMargin = 0;
    double inkRatio = 0.0;     // ink pixels / patch pixels
    // "SERIAL_PATCH_NOT_FOUND" / "SERIAL_NOT_PRINTED" / "SERIAL_PARTIAL" / "SERIAL_OFFSET"
    QStringList problems;
};

// Fraction of pixels >= the Otsu threshold of the image. Used to tell "the logo is
// not printed at all" from "the logo is printed but shifted".
double brightRatio(const QImage& img);

// Ink geometry of a field printed on a white patch (serial id, lot code, ...).
// minMarginPx / minInkRatio <= 0 disable the corresponding problem entry.
// refInkRatio / refInkWidth are the values measured on a good sample; when given,
// a field that carries noticeably less ink (or a narrower ink block) is reported
// as SERIAL_PARTIAL - faint or partly missing print - instead of SERIAL_OFFSET,
// because in that case the offsets are measured against a truncated ink block.
SerialGeometry analyzeSerialGeometry(const QImage& roi, int minMarginPx, double minInkRatio,
                                    double refInkRatio = 0.0, int refInkWidth = 0);

// Dark-ink density of a multi-line text block (darkOnLight = polarity-normalised
// image the OCR lines are cut from). Only the rows of the given bands count, so
// the empty margins around the print do not dilute the ratio.
//
//   inkRatio = tight-ink pixels inside the bands / band pixels
//   tight    = value < p2 + 0.22 * (p50 - p2)
//
// The ink gate runs BEFORE the text verdict: a faint print like NG_02 still has
// every line legible for the OCR, so without this gate the improved OCR would
// turn that defective board into a textBlock PASS.
struct TextBlockInk {
    double inkRatio = 0.0;
    int bandCount = 0;
    // "TEXT_NOT_PRINTED" when inkRatio < minInkRatio (minInkRatio <= 0 disables);
    // "TEXT_FAINT (inkRatio=... < ...)" when refInkRatio > 0 and faintInkFactor
    // > 0 and inkRatio < faintInkFactor * refInkRatio.
    QStringList problems;
};

TextBlockInk analyzeTextBlockInk(const QImage& darkOnLight, const QVector<TextLineBand>& bands,
                                 double minInkRatio, double refInkRatio, double faintInkFactor);
