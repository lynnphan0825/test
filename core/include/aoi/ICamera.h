#pragma once

#include <string>

#include "aoi/CameraConfig.h"
#include "aoi/Frame.h"

namespace aoi {

    // The only interface the rest of the system knows about.
    //
    // Rule: nothing above this interface may call a vendor SDK. The Qt UI never
    // touches a camera directly; it gets frames from an application service that
    // owns an ICamera.
    class ICamera {
    public:
        virtual ~ICamera() = default;

        virtual bool open(const CameraConfig& cfg) = 0;

        // Blocks up to timeoutMs waiting for one frame.
        // Returns false on timeout or error; `out` is untouched on failure.
        virtual bool grab(Frame& out, int timeoutMs) = 0;

        virtual void close() = 0;

        virtual const char* name() const = 0;

        virtual std::string lastError() const { return {}; }
    };

} // namespace aoi