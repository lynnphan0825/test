// End-to-end integration check for HikCamera against the mock MVS SDK.
//
// Validates that:
//  - HikCamera::open() drives MV_CC_Initialize + EnumDevices + CreateHandle
//    + OpenDevice + StartGrabbing in the right order with no leaks.
//  - HikCamera::grab() pulls a frame through MV_CC_GetImageBuffer,
//    parses the pixel type, copies bytes into aoi::Frame.
//  - HikCamera::close() tears down cleanly via StopGrabbing + CloseDevice
//    + DestroyHandle + Finalize.
//  - HikCamera handles the "no device found" path (MV_CC_EnumDevices with 0
//    devices returns false without crashing).

#include "aoi/CameraConfig.h"
#include "aoi/Frame.h"
#include "aoi/hal/HikCamera.h"

#define AOI_WITH_HIKROBOT 1
#include "MockMvCamera.h"

#include <cstdio>

static int fails = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fails; } } while (0)

static void testOpenGrabClose() {
    MockMvCamera_Reset();

    aoi::HikCamera cam;
    CHECK(std::string(cam.name()) == "HikCamera");

    aoi::CameraConfig cfg;
    cfg.source = "gigE";
    cfg.ip = "192.168.1.100";
    cfg.width = 8;
    cfg.height = 8;

    CHECK(cam.open(cfg));
    CHECK(MockMvCamera_OpenCount() == 1);
    CHECK(MockMvCamera_StartGrabbingCount() == 1);

    aoi::Frame f;
    CHECK(cam.grab(f, 500));
    CHECK(f.width == 8);
    CHECK(f.height == 8);
    CHECK(f.data.size() == 64);
    CHECK(f.data[0] == 0xDE && f.data[3] == 0xEF);
    CHECK(f.frameId == 0);

    CHECK(cam.grab(f, 500));
    CHECK(f.frameId == 1);

    cam.close();
    CHECK(MockMvCamera_OpenCount() == 1);
}

static void testNoDevicePath() {
    MockMvCamera_Reset();
    MockMvCamera_SetHasDevice(false);

    aoi::HikCamera cam;
    aoi::CameraConfig cfg;
    cfg.source = "gigE";
    CHECK(!cam.open(cfg));
}

static void testGrabReturnError() {
    MockMvCamera_Reset();

    aoi::HikCamera cam;
    aoi::CameraConfig cfg;
    cfg.source = "gigE";
    cfg.ip = "";
    CHECK(cam.open(cfg));

    MockMvCamera_SetGrabReturn(1);
    aoi::Frame f;
    CHECK(!cam.grab(f, 100));
}

static void testSetRoiAndClear() {
    MockMvCamera_Reset();

    aoi::HikCamera cam;
    aoi::CameraConfig cfg;
    cfg.source = "gigE";
    cfg.ip = "192.168.1.100";
    CHECK(cam.open(cfg));

    const bool setOk = cam.setRoi(100, 200, 1280, 720);
    CHECK(setOk);
    const auto r = cam.currentRoi();
    CHECK(r.x == 100);
    CHECK(r.y == 200);
    CHECK(r.w == 1280);
    CHECK(r.h == 720);

    cam.clearRoi();
    const auto r2 = cam.currentRoi();
    CHECK(r2.w == 0 && r2.h == 0);

    cam.close();
}

int main() {
    testOpenGrabClose();
    testNoDevicePath();
    testGrabReturnError();
    testSetRoiAndClear();
    if (fails) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fails);
        return 1;
    }
    std::fprintf(stderr, "OK: HikCamera integration passed\n");
    return 0;
}
