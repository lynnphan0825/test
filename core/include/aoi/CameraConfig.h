#pragma once

#include <cstdint>
#include <string>

namespace aoi {

    /*
    ===================================================================================
        Camera parameters from research.
        Values below are the qualified baseline measured on the AOI station:
        MV-CS200-10GC, IMX183, 5472x3648, 2.4um, Bayer BG 8
    ===================================================================================
    */
    struct CameraConfig {
        std::string source = "file"; // "file" = folder image | "gigE" / "gige" | "usb3"

        std::string ip = "192.168.100.10"; // gigE only

        std::string filePattern; // file only

        // Acquisition parameters
        std::int64_t exposureUs = 200000; // 400 ms
        double gainDb = 3.0;
        int blackLevel = 0;
        bool autoWhiteBalanceOnce = true;
        double frameRateFps = 5.0;
        bool frameRateEnabled = true;

        // GigE transport & SDK buffering
        // gigePacketSize: 0 = auto probe via MV_CC_GetOptimalPacketSize (e.g. 8192/1500) -- in PC is 8164 | 0x108000a - BayerBG8
        int gigePacketSize = 0;
        // Number of internal driver image buffer nodes [1..30]
        int grabImageNodeNum = 4;

        // 0 means "native resolution"
        int width = 0;
        int height = 0;

        // cropPct: percent of sensor area to KEEP, centered (100 = full frame).
        int cropPct = 100;
        // cropMode: 0=Off, 1=Hardware (sensor-side ROI via MVS SDK).
        int cropMode = 0;
    };

} // namespace aoi