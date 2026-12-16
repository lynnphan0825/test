#pragma once

#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>

#include "InspectionTypes.h"

struct Recipe {
    QString productName;
    QVector<RoiDef> rois;
    QSize frameSize;        // frame size the ROIs were authored against; invalid if unknown
    int frameCropPct = 0;   // crop percentage recorded with the frame size

    bool isValid() const { return !rois.isEmpty(); }

    static Recipe loadFromJson(const QString& path, QString* error = nullptr);

    // Writes the recipe as indented JSON. The inspection runner reads recipes from
    // the deployed recipes directory, so the same bytes are mirrored there
    // (Recipe::recipesDir()) whenever that differs from path.
    bool saveToJson(const QString& path, QString* error = nullptr) const;

    // First existing recipes directory out of appDir/data/recipes, ../data/recipes,
    // data/recipes. Empty when none exists.
    static QString recipesDir(QString* error = nullptr);

    // Directory the Bounded page writes recipes to: <AOI_DATA_SOURCE_DIR>/recipes
    // when that directory exists, otherwise the deployed recipes directory.
    static QString recipesWriteDir();

    // Scans data/recipes/ for *.json files. Returns stem names sorted alphabetically.
    // Returns an empty list if no recipes directory is found.
    static QStringList listAvailableProducts(QString* error = nullptr);
};

Recipe makeDefaultRecipe();
