#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace aoi {

// Pixel layout of the buffer in Frame::data. Kept deliberately small: only the
// formats this station actually produces.
enum class PixelFormat {
    Mono8,    // 1 channel, 1 byte per pixel
    BayerBG8, // 1 channel, raw colour mosaic (what the IMX183 delivers)
    Bgr8,     // 3 channels, B,G,R order
};

// A plain image buffer. No OpenCV, no Qt.
//
// Deliberate design choice: the camera layer must not depend on OpenCV or Qt so
// that it can be built and tested on any machine, and so the vendor SDK boundary
// stays free of third-party types. Conversion to cv::Mat happens in `vision`.
struct Frame {
    int width = 0;
    int height = 0;
    int channels = 0;
    std::size_t stride = 0; // bytes per row, may be padded
    PixelFormat format = PixelFormat::Mono8;
    std::uint64_t frameId = 0;
    std::vector<std::uint8_t> data;

    bool empty() const { return data.empty() || width <= 0 || height <= 0 || channels <= 0; }
};

} // namespace aoi
