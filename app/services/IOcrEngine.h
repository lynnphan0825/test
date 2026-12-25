#pragma once

#include <QImage>
#include <QString>
#include <QStringList>

#include <memory>

#include "InspectionTypes.h"

// One OCR call reads ONE preprocessed image (a single text line of a block, or
// a single-line field such as the serial id).
struct OcrLineOptions {
    int psm = 7;
    QString whitelist;
    double minConf = 60.0;  // token kept when TSV word conf or mean char conf >= this
    int minAreaPx = 16;     // token bbox area below this is treated as speckle
};

struct OcrLineResult {
    QString text;             // kept tokens joined with a space
    QStringList charConfLog;  // "B:94", "O:95", ... per-character confidence
    QStringList dropped;      // tokens filtered out (word conf / char conf / area)
    double minCharConf = 0.0;
    double meanCharConf = 0.0;
    QString error;            // non-empty: the call failed (text is empty)
};

class IOcrEngine {
public:
    virtual ~IOcrEngine() = default;

    // Recognize one line image. Must be safe to call concurrently from several
    // threads (the text block runs its lines in parallel).
    virtual OcrLineResult recognizeLine(const QImage& lineImage,
                                        const OcrLineOptions& opts) const = 0;

    virtual QString name() const = 0;
};

std::unique_ptr<IOcrEngine> createOcrEngine();
