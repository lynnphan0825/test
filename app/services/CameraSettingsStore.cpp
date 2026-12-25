#include "CameraSettingsStore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSaveFile>

#include <algorithm>

namespace aoi {
namespace {

constexpr int kCropPctMin = 1;
constexpr int kCropPctMax = 100;

} // namespace

QString cameraSettingsPath() {
    return QDir(QCoreApplication::applicationDirPath())
        .filePath(QStringLiteral("camera_settings.json"));
}

bool loadCameraSettings(const QString& path, CameraConfig& cfg, QString* error) {
    QFile f(path);
    if (!f.exists()) {
        if (error) error->clear();
        return false;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("cannot open %1: %2").arg(path, f.errorString());
        return false;
    }

    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error) {
            *error = QStringLiteral("parse error at offset %1: %2")
                .arg(pe.offset).arg(pe.errorString());
        }
        return false;
    }
    const QJsonObject o = doc.object();

    const auto readInt = [&o](const char* key, int fallback) {
        const QJsonValue v = o.value(QLatin1String(key));
        return v.isDouble() ? v.toInt() : fallback;
    };
    const auto readDouble = [&o](const char* key, double fallback) {
        const QJsonValue v = o.value(QLatin1String(key));
        return v.isDouble() ? v.toDouble() : fallback;
    };
    const auto readBool = [&o](const char* key, bool fallback) {
        const QJsonValue v = o.value(QLatin1String(key));
        return v.isBool() ? v.toBool() : fallback;
    };
    const auto readString = [&o](const char* key, const std::string& fallback) {
        const QJsonValue v = o.value(QLatin1String(key));
        const QString s = v.isString() ? v.toString() : QString();
        return s.isEmpty() ? fallback : s.toStdString();
    };

    // Build the new config first; cfg is only replaced once the file is valid.
    CameraConfig out = cfg;
    out.source = readString("source", cfg.source);
    out.ip = readString("ip", cfg.ip);

    const auto exposure = static_cast<std::int64_t>(
        readDouble("exposureUs", static_cast<double>(cfg.exposureUs)));
    if (exposure > 0) out.exposureUs = exposure;
    out.gainDb = readDouble("gainDb", cfg.gainDb);
    out.blackLevel = readInt("blackLevel", cfg.blackLevel);
    out.autoWhiteBalanceOnce = readBool("autoWhiteBalanceOnce", cfg.autoWhiteBalanceOnce);

    const double fps = readDouble("frameRateFps", cfg.frameRateFps);
    if (fps > 0.0) out.frameRateFps = fps;
    out.frameRateEnabled = readBool("frameRateEnabled", cfg.frameRateEnabled);

    const int packetSize = readInt("gigePacketSize", cfg.gigePacketSize);
    if (packetSize >= 0) out.gigePacketSize = packetSize;
    const int nodeNum = readInt("grabImageNodeNum", cfg.grabImageNodeNum);
    if (nodeNum > 0) out.grabImageNodeNum = nodeNum;

    out.width = std::max(0, readInt("width", cfg.width));
    out.height = std::max(0, readInt("height", cfg.height));

    const int cropMode = readInt("cropMode", cfg.cropMode);
    if (cropMode == 0 || cropMode == 1) out.cropMode = cropMode;
    out.cropPct = std::clamp(readInt("cropPct", cfg.cropPct), kCropPctMin, kCropPctMax);

    cfg = out;
    return true;
}

bool saveCameraSettings(const QString& path, const CameraConfig& cfg, QString* error) {
    QJsonObject o;
    o.insert(QStringLiteral("source"), QString::fromStdString(cfg.source));
    o.insert(QStringLiteral("ip"), QString::fromStdString(cfg.ip));
    o.insert(QStringLiteral("exposureUs"), static_cast<qint64>(cfg.exposureUs));
    o.insert(QStringLiteral("gainDb"), cfg.gainDb);
    o.insert(QStringLiteral("blackLevel"), cfg.blackLevel);
    o.insert(QStringLiteral("autoWhiteBalanceOnce"), cfg.autoWhiteBalanceOnce);
    o.insert(QStringLiteral("frameRateFps"), cfg.frameRateFps);
    o.insert(QStringLiteral("frameRateEnabled"), cfg.frameRateEnabled);
    o.insert(QStringLiteral("gigePacketSize"), cfg.gigePacketSize);
    o.insert(QStringLiteral("grabImageNodeNum"), cfg.grabImageNodeNum);
    o.insert(QStringLiteral("width"), cfg.width);
    o.insert(QStringLiteral("height"), cfg.height);
    o.insert(QStringLiteral("cropMode"), cfg.cropMode);
    o.insert(QStringLiteral("cropPct"), cfg.cropPct);

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = QStringLiteral("cannot write %1: %2").arg(path, f.errorString());
        return false;
    }
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error) *error = QStringLiteral("cannot save %1: %2").arg(path, f.errorString());
        return false;
    }
    return true;
}

} // namespace aoi
