#pragma once

#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>

// One ROI in a recipe. type is "text" (OCR) or "logo" (template matching).
// For "text": whitelist, psm apply.
// For "logo": templatePath required (relative to recipe dir or absolute).
struct RoiDef {
    QString name;
    QRect   roi;
    QString type;            // "text" or "logo"
    QString whitelist;
    int     psm = 7;
    bool    invert = false;  // default false; recipe can override per field
    QString templatePath;    // absolute path to template image (for "logo")
    double  matchThreshold = 0.85; // normalized cross-correlation min for "logo"
    bool    enabled = true;  // false: field stays in the recipe but is not inspected
    QString expected;        // expected text, carried through for recipe authoring
    // Text validation (recipe driven, see TextRules.h). expectedText lists every
    // line the field must produce; format is a full-match regex for variable
    // values such as a serial id. Both empty = legacy "readable = pass".
    QStringList expectedText;
    QString format;
    // Repair OCR confusions (I/| -> digit) only where expectedText proves a
    // digit belongs. Ignored when expectedText is empty.
    bool ambiguousFix = true;
    // Ignore trailing . , ; : on each OCR line before comparing (Tesseract adds a
    // full stop that the print may not have). Applies to format checks too.
    bool ignoreTrailingPunct = true;
    // Print geometry (see InkRules.h). 0 = the check is disabled, so recipes
    // written before these keys existed keep the old behaviour.
    int    minMarginPx = 0;   // min distance (px) from the white patch edge to the ink
    double minInkRatio = 0.0; // min ink (logo: bright) fraction before "not printed"
    int    maxShiftPx = 0;    // logo only: max |dx|/|dy| of the match peak centre
    // Reference measurements from a good sample, used to tell a faint/partial
    // serial print (SERIAL_PARTIAL) from a real offset. 0 = not configured.
    double refInkRatio = 0.0; // good sample's inkRatio (serial geometry)
    int    refInkWidth = 0;   // good sample's ink block width in px
    // Multi-line text block only: a board whose inkRatio falls below
    // faintInkFactor * refInkRatio is TEXT_FAINT even when the OCR still reads
    // every line (faint print). 0 = ink gate disabled, so recipes written before
    // this key keep the old behaviour.
    double faintInkFactor = 0.0;
};

// One ROI result from a scan.
struct RoiResult {
    QString name;
    QString type;
    QString text;            // recognized text with '*' for low-conf chars (CLI: same as rawText)
    QString rawText;         // recognized text without '*' markers
    double  score = 0.0;     // for "logo": normalized cross-correlation (0..1)
    double  meanConfidence = 0.0;
    int     lowConfCount = 0;
    bool    pass = false;
    QString error;           // empty if valid
    // Logo only: offset of the best-match window centre from the ROI centre, in
    // pixels, signed. matchPeakValid is false when there was no sliding search.
    bool    matchPeakValid = false;
    int     matchDx = 0;
    int     matchDy = 0;
    // Measured print density, carried so the ink calibration CSV can log the
    // exact numbers behind each verdict. < 0 means "not measured" (e.g. logo,
    // productName / fccId rows).
    double  inkRatio = -1.0; // textBlock: block ink ratio; serial: geometry ink ratio
    int     inkWidth = -1;   // serial geometry: ink block width in px
};

// Whole-inspection result.
struct InspectionResult {
    bool    valid = false;
    QString error;
    QVector<RoiResult> rois;
    qint64  elapsedMs = 0;
    bool    overallPass = true;
};
