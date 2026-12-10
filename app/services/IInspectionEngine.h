#pragma once

#include <QImage>
#include <QString>
#include <QVector>

#include "InspectionTypes.h"

class IOcrEngine;
class ITemplateMatcher;

class IInspectionEngine {
public:
    virtual ~IInspectionEngine() = default;

    virtual InspectionResult inspect(const QImage& frame,
                                    const QVector<RoiDef>& rois) = 0;

    virtual QString name() const = 0;
};

std::unique_ptr<IInspectionEngine> createInspectionEngine();
