#pragma once

#include <QImage>
#include <QString>

#include "InspectionTypes.h"

class IOcrEngine {
public:
    virtual ~IOcrEngine() = default;

    // Recognize text from a single ROI image. Returns the recognized text
    // and per-character confidence; chars below confidenceThreshold (0..100)
    // are replaced with '*' in text. rawText holds the original (unmarked).
    virtual RoiResult recognize(const QString& name,
                                const QImage& roi,
                                const RoiDef& def,
                                double confidenceThreshold = 70.0) = 0;

    virtual QString name() const = 0;
};

std::unique_ptr<IOcrEngine> createOcrEngine();
