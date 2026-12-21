#pragma once

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include "aoi/ICamera.h"

namespace aoi {

    // Replays images from disk as if they were a camera.
    //
    // This is what lets the whole application be developed and tested on a PC with
    // no AOI hardware attached. Frames cycle newest-first (fallback to filename).
    class FileCamera final : public ICamera {
    public:
        bool open(const CameraConfig& cfg) override;
        bool grab(Frame& out, int timeoutMs) override;
        void close() override;
        const char* name() const override { return "FileCamera"; }

        std::size_t frameCount() const;
        std::string lastError() const override;

    private:
        void closeLocked();
        void setLastErrorLocked(std::string msg);

        mutable std::mutex mutex_;
        std::condition_variable cv_;
        std::vector<std::filesystem::path> files_;
        std::size_t next_ = 0;
        std::uint64_t frameId_ = 0;
        std::chrono::microseconds framePeriod_{ 0 };
        std::chrono::steady_clock::time_point nextFrame_{};
        bool stopped_ = false;
        bool firstGrab_ = true;
        std::string lastError_;
    };

} // namespace aoi