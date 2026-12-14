#pragma once

#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>

#include "InspectionTypes.h"

struct Recipe {
    QString productName;
    QVector<RoiDef> rois;

    bool isValid() const { return !rois.isEmpty(); }

    static Recipe loadFromJson(const QString& path, QString* error = nullptr);

    // Scans data/recipes/ for *.json files. Returns stem names sorted alphabetically.
    // Returns an empty list if no recipes directory is found.
    static QStringList listAvailableProducts(QString* error = nullptr);
};

Recipe makeDefaultRecipe();
