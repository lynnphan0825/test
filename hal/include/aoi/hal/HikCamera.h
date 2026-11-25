#pragma once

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

private:
    void* handle_ = nullptr; // opaque MVS device handle
    void* payload_ = nullptr;
    bool grabbing_ = false;
};

} // namespace aoi
