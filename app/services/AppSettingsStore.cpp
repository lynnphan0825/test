#include "AppSettingsStore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

#include <algorithm>

QString appSettingsPath() {
    return QDir(QCoreApplication::applicationDirPath())
        .filePath(QStringLiteral("app_settings.json"));
}

QString findAppSettingsFile() {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        appDir + QStringLiteral("/app_settings.json"),
        appDir + QStringLiteral("/data/app_settings.json"),
        appDir + QStringLiteral("/../data/app_settings.json"),
        QDir::currentPath() + QStringLiteral("/data/app_settings.json"),
        QDir::currentPath() + QStringLiteral("/app/app_settings.json"),
    };
    for (const QString& path : candidates) {
        if (QFileInfo::exists(path)) return QDir::cleanPath(path);
    }
    return QString();
}

bool loadAppSettings(const QString& path, AppSettings& settings, QString* error) {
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

    // Build the new settings first; settings is only replaced once the file is valid.
    AppSettings out = settings;
    const QJsonValue delay = doc.object().value(QStringLiteral("capturingDelayMs"));
    if (delay.isDouble()) {
        out.capturingDelayMs = std::clamp(delay.toInt(kCapturingDelayDefaultMs),
                                          kCapturingDelayMinMs, kCapturingDelayMaxMs);
    }
    settings = out;
    if (error) error->clear();
    return true;
}
