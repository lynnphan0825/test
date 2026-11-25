#include "aoi/FileCamera.h"

#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: aoi_tests <image-dir-or-file>\n");
        return 2;
    }

    aoi::CameraConfig cfg;
    cfg.source = "file";
    cfg.filePattern = argv[1];

    aoi::FileCamera camera;
    if (!camera.open(cfg)) {
        std::fprintf(stderr, "FAIL: could not open source '%s'\n", argv[1]);
        return 1;
    }

    std::printf("FileCamera opened '%s' with %zu frame(s)\n", argv[1], camera.frameCount());

    for (int i = 0; i < 3; ++i) {
        aoi::Frame frame;
        if (!camera.grab(frame, 1000)) {
            std::fprintf(stderr, "FAIL: grab #%d\n", i);
            return 1;
        }
        if (frame.empty()) {
            std::fprintf(stderr, "FAIL: frame #%d is empty\n", i);
            return 1;
        }
        std::printf("  frame %llu: %dx%d ch=%d stride=%zu format=%d\n",
                    static_cast<unsigned long long>(frame.frameId), frame.width, frame.height,
                    frame.channels, frame.stride, static_cast<int>(frame.format));
    }

    camera.close();
    std::printf("OK: FileCamera grabbed 3 frames\n");
    return 0;
}
