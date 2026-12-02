// Compile-time verification of HikCamera.cpp.
//
// Builds hal/src/HikCamera.cpp against a mock MVS SDK (tests/mock/MvCameraControl.h)
// to catch syntax errors, type mismatches, and missing function declarations
// without requiring a real Hikrobot MVS SDK install.
//
// This is what runs in CI / pre-flight on the dev laptop. On the production PC,
// HikCamera.cpp is rebuilt against the real SDK via build_production.bat.

#include "aoi/CameraConfig.h"
#include "aoi/Frame.h"
#include "aoi/hal/HikCamera.h"

#define AOI_WITH_HIKROBOT 1
#include "MvCameraControl.h"

#include <cstdio>

int main() {
    aoi::HikCamera cam;
    std::printf("[verify] HikCamera name=%s\n", cam.name());

    aoi::CameraConfig cfg;
    cfg.source = "gigE";
    cfg.ip = "192.168.1.100";
    cfg.width = 5472;
    cfg.height = 3648;
    cfg.exposureUs = 20000;
    cfg.gainDb = 0.0f;
    cfg.blackLevel = 0;
    cfg.frameRateEnabled = true;
    cfg.frameRateFps = 5.0f;

    cam.open(cfg);
    aoi::Frame f;
    cam.grab(f, 500);
    cam.close();
    std::printf("[verify] HikCamera compiled cleanly against mock MVS SDK\n");
    return 0;
}
