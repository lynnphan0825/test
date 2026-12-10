#pragma once

#include <QImage>
#include <QString>

#include "InspectionTypes.h"

class ITemplateMatcher {
public:
    virtual ~ITemplateMatcher() = default;

    // Compare a captured ROI against a reference template image.
    // Returns normalized cross-correlation score in [0, 1].
    // 1.0 = identical, 0.0 = uncorrelated.
    virtual RoiResult match(const QString& name,
                            const QImage& roi,
                            const RoiDef& def) = 0;

    virtual QString name() const = 0;
};

std::unique_ptr<ITemplateMatcher> createTemplateMatcher();
