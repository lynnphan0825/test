#pragma once

#include <string>

#include "aoi/ICamera.h"

namespace aoi {

// Real Hikrobot GigE backend (MV-CS200-10GC).
//
// Compiled only when -DAOI_WITH_HIKROBOT=ON. See hal/CMakeLists.txt.
//
// To implement on the AOI PC, read the shipped C++ samples first:
//   <MVS>/Development/Samples/C++/GrabImage
//   <MVS>/Development/Samples/C++/GrabImage_Thread
// Map CameraConfig onto the GenICam features already identified:
//   ExposureTime, ExposureAuto=Off, Gain, GainAuto, BlackLevel,
//   BalanceWhiteAuto=Once, AcquisitionFrameRate(Enable), PixelFormat, TriggerMode=Off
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

    // Apply a centered crop region. offsetX/offsetY are top-left in pixels
    // relative to the full sensor; width/height are the cropped size.
    // On MVS branch: stops grabbing, sets OffsetX/OffsetY/Width/Height on
    // the sensor, restarts grabbing. On MOCK branch: applies a Qt-side
    // QImage::copy() after each grab() until close() or setRoi(0,0,0,0).
    // Returns true on success (MVS) or always true (MOCK).
    bool setRoi(int offsetX, int offsetY, int width, int height);

    // Apply a centered crop of the given width/height. The actual sensor
    // values for Width/Height are snapped to nInc and may differ slightly
    // from the requested ones; this routine then computes OffsetX/OffsetY
    // so the cropped region is centered in the full sensor frame.
    //
    // Procedure (MVS / GenICam safe ROI write):
    //   1. StopGrabbing (if running).
    //   2. Set OffsetX = 0, OffsetY = 0 (avoid clamp when expanding).
    //   3. Read MVCC_INTVALUE for Width, Height, OffsetX, OffsetY (nInc of
    //      OffsetX may differ from Width, so we read all four).
    //   4. Round requested w/h down to nInc multiple, clamp to [nMin, nMax].
    //   5. Write Width, Height, then read back actualW, actualH.
    //   6. Compute x = (maxW - actualW) / 2, y = (maxH - actualH) / 2,
    //      round to OffsetX/OffsetY nInc, clamp, write.
    //   7. StartGrabbing. App layer picks up new actualW/actualH on next frame.
    //
    // On MOCK: no-op (returns true) - software crop is handled at the
    // grab() layer via currentRoi_.
    bool setCenteredRoi(int width, int height);

    // Disable crop. MVS: stops/restarts to revert OffsetX=0, Width=max.
    // MOCK: clears the crop region.
    void clearRoi();

    struct RoiRect { int x; int y; int w; int h; };
    RoiRect currentRoi() const { return currentRoi_; }

    // Last error string with SDK hex code, populated by open()/grab()/close().
    // Empty when no error. Useful for showing "0x8000000c: ..." in the UI.
    std::string lastError() const { return lastError_; }

private:
    void* handle_ = nullptr; // opaque MVS device handle
    void* payload_ = nullptr;
    bool grabbing_ = false;
    RoiRect currentRoi_{0, 0, 0, 0}; // (0,0,0,0) = no crop
    std::string lastError_;

    void setLastError(const char* what, int ret);
    void setLastError(const std::string& msg);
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
