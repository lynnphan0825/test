#include "Recipe.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "AppLogger.h"

Recipe Recipe::loadFromJson(const QString& path, QString* error) {
    Recipe r;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open recipe: %1").arg(path);
        return r;
    }
    QJsonParseError pe;
    const auto doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError) {
        if (error) *error = QStringLiteral("Parse error: %1").arg(pe.errorString());
        return r;
    }
    const auto obj = doc.object();
    r.productName = obj.value(QStringLiteral("productName")).toString();
    const auto arr = obj.value(QStringLiteral("fields")).toArray();
    for (const auto& v : arr) {
        const auto fo = v.toObject();
        RoiDef rd;
        rd.name         = fo.value(QStringLiteral("name")).toString();
        rd.type         = fo.value(QStringLiteral("type")).toString(QStringLiteral("text"));
        rd.whitelist    = fo.value(QStringLiteral("whitelist")).toString();
        rd.psm          = fo.value(QStringLiteral("psm")).toInt(7);
        rd.templatePath = fo.value(QStringLiteral("templatePath")).toString();
        rd.matchThreshold = fo.value(QStringLiteral("matchThreshold")).toDouble(0.85);
        const auto roi = fo.value(QStringLiteral("roi")).toObject();
        rd.roi = QRect(
            roi.value(QStringLiteral("x")).toInt(0),
            roi.value(QStringLiteral("y")).toInt(0),
            roi.value(QStringLiteral("w")).toInt(0),
            roi.value(QStringLiteral("h")).toInt(0));
        r.rois.push_back(rd);
    }
    return r;
}

Recipe makeDefaultRecipe() {
    Recipe r;
    r.productName = QStringLiteral("default");
    return r;
}
