#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "aoi/ICamera.h"

namespace aoi {

struct RoiRect { int x; int y; int w; int h; };

// Replays images from disk as if they were a camera.
//
// This is what lets the whole application be developed and tested on a PC with
// no AOI hardware attached. Frames cycle in sorted filename order.
class FileCamera final : public ICamera {
public:
    bool open(const CameraConfig& cfg) override;
    bool grab(Frame& out, int timeoutMs) override;
    void close() override;
    const char* name() const override { return "FileCamera"; }

    std::size_t frameCount() const { return files_.size(); }

    std::string lastError() const { return lastError_; }

private:
    void setLastError(std::string msg);

    std::vector<std::filesystem::path> files_;
    std::size_t next_ = 0;
    std::uint64_t frameId_ = 0;
    std::chrono::microseconds framePeriod_{0};
    std::chrono::steady_clock::time_point nextFrame_{};
    std::string lastError_;
    RoiRect currentRoi_{0, 0, 0, 0}; // software crop rect (0,0,0,0 = no crop)
};

} // namespace aoi
