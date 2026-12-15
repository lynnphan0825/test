#pragma once

#include <cstdint>
#include <string>

namespace aoi {

/*
===================================================================================
    Camera parameters come from data (a recipe), never from hardcoded constants.
    Values below are the qualified baseline measured on the AOI station: 
    MV-CS200-10GC, IMX183, 5472x3648, 2.4um, Bayer BG 8
===================================================================================
*/
struct CameraConfig {
    std::string source = "file"; // "file" = folder image | "gige" = real Hikrobot camera

    std::string ip = "192.168.100.10"; // gige only

    std::string filePattern; // file only

    // Acquisition parameters
    std::int64_t exposureUs = 480000; // 480 ms
    double gainDb = 0.0;
    int blackLevel = 0;
    bool autoWhiteBalanceOnce = true;
    double frameRateFps = 5.0;
    bool frameRateEnabled = true;
    // add another parameters if needed

    // 0 means "native resolution"
    int width = 0;
    int height = 0;

    // cropPct: percent of sensor area to KEEP, centered (100 = full frame).
    int cropPct = 100;
    // cropMode: 0=Off, 1=Hardware (sensor-side ROI via MVS SDK).
    // Software (Qt-side) crop was removed; only Off and Hardware are supported.
    int cropMode = 0;
};

} // namespace aoi
