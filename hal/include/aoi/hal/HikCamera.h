#pragma once

#include <mutex>
#include <string>

#include "aoi/ICamera.h"

namespace aoi {

    // Real Hikrobot [GigE] / USB3 backend (MV-CS200-10GC).
    //
    // Compiled only when -DAOI_WITH_HIKROBOT=ON. See hal/CMakeLists.txt.
    //
    // Map CameraConfig onto GenICam features:
    //   AcquisitionMode=Continuous, TriggerMode=Off,
    //   ExposureTime, ExposureAuto=Off, Gain, GainAuto=Off, BlackLevel,
    //   BalanceWhiteAuto=Once/Off, AcquisitionFrameRate(Enable), GevSCPSPacketSize
    class HikCamera final : public ICamera {
    public:
        HikCamera();
        ~HikCamera() override;

        HikCamera(const HikCamera&) = delete;
        HikCamera& operator=(const HikCamera&) = delete;

        bool open(const CameraConfig& cfg) override;
        bool grab(Frame& out, int timeoutMs) override;
        void close() override;
        const char* name() const override { return "HikCamera"; }

        // Stops grabbing, sets OffsetX/OffsetY/Width/Height on the sensor,
        // restarts grabbing. Returns true on success.
        bool setRoi(int offsetX, int offsetY, int width, int height);

        // Apply a centered crop of the given width/height.
        bool setCenteredRoi(int width, int height);

        // Disable hardware crop. Stops/restarts to revert OffsetX=0, OffsetY=0, Width/Height=max.
        void clearRoi();

        struct RoiRect { int x; int y; int w; int h; };
        RoiRect currentRoi() const;

        // Last error string with SDK hex code, populated by open()/grab()/close().
        std::string lastError() const override;

    private:
        void closeLocked();
        bool applyCenteredRoiStoppedLocked(int width, int height);
        bool clearRoiStoppedLocked();
        void setLastError(const char* what, int ret);
        void setLastError(const std::string& msg);

        mutable std::mutex opMutex_;
        mutable std::mutex errMutex_;

        void* handle_ = nullptr; // opaque MVS device handle
        bool grabbing_ = false;
        bool sdkInitialized_ = false;
        bool loggedFirstFrame_ = false;
        RoiRect currentRoi_{ 0, 0, 0, 0 };
        std::string lastError_;
    };

} // namespace aoi

// C-compatible function table mirroring the MVS SDK's MV_CC_* entry points.
// Used for unit tests to inject mock implementations without needing a real
// MvCameraControl.dll. See tests/verify_hikcamera_integration.cpp.
extern "C" struct MvsFnTable {
    int (*Initialize)();
    int (*Finalize)();
    int (*EnumDevices)(unsigned int, void*);
    int (*CreateHandle)(void**, const void*);
    int (*DestroyHandle)(void*);
    int (*OpenDevice)(void*, unsigned int, unsigned short);
    int (*CloseDevice)(void*);
    int (*StartGrabbing)(void*);
    int (*StopGrabbing)(void*);
    int (*GetImageBuffer)(void*, void*, int);
    int (*FreeImageBuffer)(void*, void*);
    int (*SetEnumValue)(void*, const char*, unsigned int);
    int (*SetIntValue)(void*, const char*, int);
    int (*SetFloatValue)(void*, const char*, float);
    int (*SetBoolValue)(void*, const char*, bool);
    int (*GetIntValue)(void*, const char*, void*);
    int (*ConvertPixelTypeEx)(void*, void*);
};

// Test-only injection entry point. Pass nullptr to clear injection.
extern "C" void HikCamera_InjectMvsSdkForTesting(const MvsFnTable* table);