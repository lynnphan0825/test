#include "aoi/FileCamera.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <system_error>
#include <thread>

namespace fs = std::filesystem;

namespace aoi {
namespace {

std::uint16_t le16(const unsigned char* p) {
    return static_cast<std::uint16_t>(p[0] | (static_cast<std::uint16_t>(p[1]) << 8));
}

std::uint32_t le32(const unsigned char* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

std::int32_t le32s(const unsigned char* p) { return static_cast<std::int32_t>(le32(p)); }

// Minimal, dependency-free reader for uncompressed BMP (24-bit from MVS/Paint,
// 32-bit from System.Drawing). Other depths are rejected explicitly rather than
// silently producing garbage.
bool loadBmp(const fs::path& path, Frame& out) {
    std::ifstream f(path, std::ios::binary);

    if (!f) return false;

    f.seekg(0, std::ios::end);
    const auto endPos = f.tellg();
    if (endPos <= 0) return false;

    const auto size = static_cast<std::size_t>(endPos);
    f.seekg(0, std::ios::beg);
    if (size < 54) return false;

    std::vector<unsigned char> buf(size);
    f.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(size));
    if (!f) return false;

    if (buf[0] != 'B' || buf[1] != 'M') return false;

    const std::uint32_t dataOffset = le32(&buf[10]);
    const std::uint32_t headerSize = le32(&buf[14]);
    if (headerSize < 40 || size < 14u + headerSize) return false;

    const std::int32_t width = le32s(&buf[18]);
    const std::int32_t heightField = le32s(&buf[22]);
    const std::uint16_t bitsPerPixel = le16(&buf[28]);
    const std::uint32_t compression = le32(&buf[30]);

    const bool supportedDepth = (bitsPerPixel == 24 || bitsPerPixel == 32);
    if (width <= 0 || heightField == 0 || !supportedDepth || compression != 0) return false;

    const bool bottomUp = heightField > 0;
    const int height = bottomUp ? heightField : -heightField;
    const std::size_t bytesPerPixel = bitsPerPixel / 8u;

    const auto srcStride = ((static_cast<std::size_t>(width) * bytesPerPixel + 3u) / 4u) * 4u;
    const auto needed = static_cast<std::size_t>(dataOffset) + srcStride * static_cast<std::size_t>(height);
    if (needed > size) return false;

    out.width = width;
    out.height = height;
    out.channels = 3;
    out.format = PixelFormat::Bgr8;
    out.stride = static_cast<std::size_t>(width) * 3u;
    out.data.resize(out.stride * static_cast<std::size_t>(height));

    for (int y = 0; y < height; ++y) {
        const int srcRow = bottomUp ? (height - 1 - y) : y;
        const unsigned char* src = buf.data() + dataOffset + srcStride * static_cast<std::size_t>(srcRow);
        unsigned char* dst = out.data.data() + out.stride * static_cast<std::size_t>(y);

        if (bytesPerPixel == 3) {
            std::memcpy(dst, src, out.stride);
        } else {
            for (int x = 0; x < width; ++x) {
                std::memcpy(dst + static_cast<std::size_t>(x) * 3u,
                            src + static_cast<std::size_t>(x) * 4u, 3u);
            }
        }
    }

    return true;
}

}

void FileCamera::setLastError(std::string msg) {
    lastError_ = std::move(msg);
}

bool FileCamera::open(const CameraConfig& cfg) {
    close();
    lastError_.clear();

    if (cfg.filePattern.empty()) {
        setLastError("filePattern is empty (set a path or directory of .bmp files)");
        return false;
    }

    const fs::path root(cfg.filePattern);
    std::error_code ec;

    if (fs::is_regular_file(root, ec)) {
        files_.push_back(root);
    } else if (fs::is_directory(root, ec)) {
        for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;

            auto ext = it->path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (ext == ".bmp") {
                files_.push_back(it->path());
            }
        }
        std::sort(files_.begin(), files_.end());
    } else {
        setLastError(std::string("path does not exist or is not accessible: ") + cfg.filePattern);
        return false;
    }

    if (files_.empty()) {
        setLastError(std::string("no .bmp files found in: ") + cfg.filePattern);
        return false;
    }

    next_ = 0;
    frameId_ = 0;

    // Software crop: store rect for grab() to apply. Default = no crop.
    currentRoi_ = {0, 0, 0, 0};
    if (cfg.cropMode == 2 && cfg.cropPct > 0 && cfg.cropPct < 100) {
        constexpr int mockW = 1920;
        constexpr int mockH = 1080;
        const int w = mockW * cfg.cropPct / 100;
        const int h = mockH * cfg.cropPct / 100;
        const int x = (mockW - w) / 2;
        const int y = (mockH - h) / 2;
        currentRoi_ = {x, y, w, h};
    }

    framePeriod_ = std::chrono::microseconds(0);
    if (cfg.frameRateEnabled && cfg.frameRateFps > 0.0) {
        framePeriod_ = std::chrono::microseconds(static_cast<std::int64_t>(1000000.0 / cfg.frameRateFps));
    }
    nextFrame_ = std::chrono::steady_clock::now();

    return true;
}

bool FileCamera::grab(Frame& out, int timeoutMs) {
    (void)timeoutMs;

    if (files_.empty()) return false;

    if (framePeriod_.count() > 0) {
        nextFrame_ += framePeriod_;
        const auto now = std::chrono::steady_clock::now();
        if (nextFrame_ < now) {
            nextFrame_ = now;
        }
        std::this_thread::sleep_until(nextFrame_);
    }

    Frame frame;
    if (!loadBmp(files_[next_], frame)) {
        setLastError("failed to load bmp: " + files_[next_].string());
        return false;
    }

    frame.frameId = frameId_++;
    out = std::move(frame);

    next_ = (next_ + 1) % files_.size();
    return true;
}

void FileCamera::close() {
    files_.clear();
    next_ = 0;
    frameId_ = 0;
    framePeriod_ = std::chrono::microseconds(0);
}

}