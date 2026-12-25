#pragma once

#include <QString>
#include <QStringList>

// One row per completed Trigger, appended to logs/ink_calibration.csv.
// The values are the actual ink measurements behind the verdict, so a batch of
// real boards gives a table to recalibrate refInkRatio / faintInkFactor from.
struct InkCalibrationRow {
    QString timestamp;          // "yyyy-MM-dd HH:mm:ss.zzz"; filled with now() when empty
    QString serial;             // serial text as read by OCR (may be empty)
    QString verdict;            // "PASS" | "NG" | "INVALID"
    double  textBlockInkRatio = -1.0; // < 0 = not measured (no textBlock row)
    double  serialInkRatio = -1.0;    // < 0 = not measured (no serial geometry)
    int     serialInkWidth = -1;      // < 0 = not measured
    QStringList errors;         // failed ROI errors, already "name: detail"
};

// <appDir>/logs/ink_calibration.csv (same folder as aoi-YYYY-MM-DD.log).
QString inkCalibrationCsvPath();

// Appends one row, writing the header first when the file is new/empty.
// Creates the parent directory if needed. Returns false and sets *error on I/O
// failure; the caller logs the warning and the inspection continues.
bool appendInkCalibrationRow(const QString& path, const InkCalibrationRow& row,
                             QString* error = nullptr);
