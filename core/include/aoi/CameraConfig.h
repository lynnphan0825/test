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

    std::string ip; // gige only

    std::string filePattern; // file only

    // Acquisition parameters
    std::int64_t exposureUs = 100000; // 100 ms, qualified value
    double gainDb = 1.0;
    int blackLevel = 0;
    bool autoWhiteBalanceOnce = true;
    double frameRateFps = 5.0;
    bool frameRateEnabled = true;
    // add another parameters if needed

    // 0 means "native resolution"
    int width = 0;
    int height = 0;
};

} // namespace aoi
