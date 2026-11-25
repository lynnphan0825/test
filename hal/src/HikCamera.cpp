#include "aoi/hal/HikCamera.h"

#include <cstdio>

namespace aoi {

// Stage 0 placeholder.
//
// Deliberately NOT implemented from memory: the MVS API surface has to be read
// from the SDK headers/samples on the AOI PC rather than guessed, otherwise we
// ship code that compiles nowhere and has to be rewritten anyway.
HikCamera::HikCamera() = default;
HikCamera::~HikCamera() { close(); }

bool HikCamera::open(const CameraConfig& cfg) {
    (void)cfg;
    std::fprintf(stderr, "HikCamera::open: not implemented yet (Stage 0 placeholder)\n");
    return false;
}

bool HikCamera::grab(Frame& out, int timeoutMs) {
    (void)out;
    (void)timeoutMs;
    return false;
}

void HikCamera::close() {
    handle_ = nullptr;
    payload_ = nullptr;
    grabbing_ = false;
}

} // namespace aoi
