#pragma once

#include <QRect>
#include <QString>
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
};

// Whole-inspection result.
struct InspectionResult {
    bool    valid = false;
    QString error;
    QVector<RoiResult> rois;
    qint64  elapsedMs = 0;
    bool    overallPass = true;
};
