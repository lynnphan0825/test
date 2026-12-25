#pragma once

#include <QString>

// Application-level settings read from app_settings.json (next to the exe, or
// data\app_settings.json). Missing file / missing key -> built-in defaults, so
// the app always starts with the safe 400 ms capturing delay.
struct AppSettings {
    // Delay between Trigger and the inspection frame capture (InspectionRunner).
    // 400 ms is the safe default; stations can lower it once verified.
    int capturingDelayMs = 400;
};

constexpr int kCapturingDelayDefaultMs = 400;
constexpr int kCapturingDelayMinMs = 0;
constexpr int kCapturingDelayMaxMs = 5000;

// <appDir>/app_settings.json
QString appSettingsPath();

// First existing candidate: appDir/app_settings.json, appDir/data/app_settings.json,
// appDir/../data/app_settings.json, cwd/data/app_settings.json,
// cwd/app/app_settings.json. Empty when none exists.
QString findAppSettingsFile();

// Returns false with an empty *error when the file does not exist (settings
// keeps its defaults), false with an error when it is unreadable/corrupt
// (settings untouched). Out-of-range values are clamped to 0..5000 ms.
bool loadAppSettings(const QString& path, AppSettings& settings, QString* error = nullptr);
