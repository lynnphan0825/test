#pragma once

#include <QRect>
#include <QString>
#include <QVector>

#include "InspectionTypes.h"

struct Recipe {
    QString productName;
    QVector<RoiDef> rois;

    bool isValid() const { return !rois.isEmpty(); }

    static Recipe loadFromJson(const QString& path, QString* error = nullptr);
};

Recipe makeDefaultRecipe();
