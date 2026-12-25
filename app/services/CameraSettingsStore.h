#pragma once

#include <QString>

#include "aoi/CameraConfig.h"

namespace aoi {

// Persists the camera settings the user applied on the Settings page so a
// station keeps source / IP / exposure / crop across restarts.
//
// File: <application dir>/camera_settings.json (next to aoi_app.exe).
// It is never hard-coded and works without a real camera. deploy.bat deletes
// any copy from out\package so the developer's file is not shipped in the zip.
// filePattern is NOT stored: the launch argument (main.cpp) owns the file source.
QString cameraSettingsPath();

// Returns true and overwrites the fields present in the file.
// Missing file: false with an empty error (caller keeps built-in defaults).
// Unreadable/corrupt file: false with error; cfg is left untouched.
bool loadCameraSettings(const QString& path, CameraConfig& cfg, QString* error = nullptr);

bool saveCameraSettings(const QString& path, const CameraConfig& cfg, QString* error = nullptr);

} // namespace aoi
