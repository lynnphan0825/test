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
//
// HikCamera loads MvCameraControl.dll at runtime via LoadLibrary + GetProcAddress.
// Tests bypass that and inject mock function pointers via the test-only
// HikCamera_InjectMvsSdkForTesting() entry point.

#include "aoi/CameraConfig.h"
#include "aoi/Frame.h"
#include "aoi/hal/HikCamera.h"

#define AOI_WITH_HIKROBOT 1
#include "MvCameraControl.h"
#include "MockMvCamera.h"

#include <cstdio>
#include <cstring>

extern "C" {
    struct MvsFnTable;
    void HikCamera_InjectMvsSdkForTesting(const MvsFnTable* table);
}

static int fails = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fails; } } while (0)

// Trampolines that adapt the mock MvCamera (which uses C++-linkage names like
// MV_CC_Initialize directly) to the C-linkage function pointer signatures that
// HikCamera's MvsFnTable expects.
static int tr_Initialize()                              { return MV_CC_Initialize(); }
static int tr_Finalize()                                { return MV_CC_Finalize(); }
static int tr_EnumDevices(unsigned int m, void* p)      { return MV_CC_EnumDevices(m, static_cast<MV_CC_DEVICE_INFO_LIST*>(p)); }
static int tr_CreateHandle(void** h, const void* d)     { return MV_CC_CreateHandle(h, static_cast<const MV_CC_DEVICE_INFO*>(d)); }
static int tr_DestroyHandle(void* h)                    { return MV_CC_DestroyHandle(h); }
static int tr_OpenDevice(void* h, unsigned int a, unsigned short s) { return MV_CC_OpenDevice(h, a, s); }
static int tr_CloseDevice(void* h)                      { return MV_CC_CloseDevice(h); }
static int tr_StartGrabbing(void* h)                    { return MV_CC_StartGrabbing(h); }
static int tr_StopGrabbing(void* h)                     { return MV_CC_StopGrabbing(h); }
static int tr_GetImageBuffer(void* h, void* f, int t)   { return MV_CC_GetImageBuffer(h, static_cast<MV_FRAME_OUT*>(f), t); }
static int tr_FreeImageBuffer(void* h, void* f)         { return MV_CC_FreeImageBuffer(h, static_cast<MV_FRAME_OUT*>(f)); }
static int tr_SetEnumValue(void* h, const char* k, unsigned int v)   { return MV_CC_SetEnumValue(h, k, v); }
static int tr_SetIntValue(void* h, const char* k, int v)             { return MV_CC_SetIntValue(h, k, v); }
static int tr_SetFloatValue(void* h, const char* k, float v)         { return MV_CC_SetFloatValue(h, k, v); }
static int tr_SetBoolValue(void* h, const char* k, bool v)            { return MV_CC_SetBoolValue(h, k, v); }
static int tr_GetIntValue(void* h, const char* k, void* v)           { return MV_CC_GetIntValue(h, k, static_cast<MVCC_INTVALUE*>(v)); }
static int tr_ConvertPixelTypeEx(void* h, void* p)       { return MV_CC_ConvertPixelTypeEx(h, static_cast<MV_CC_PIXEL_CONVERT_PARAM_EX*>(p)); }

static const MvsFnTable kMockTable = {
    tr_Initialize,
    tr_Finalize,
    tr_EnumDevices,
    tr_CreateHandle,
    tr_DestroyHandle,
    tr_OpenDevice,
    tr_CloseDevice,
    tr_StartGrabbing,
    tr_StopGrabbing,
    tr_GetImageBuffer,
    tr_FreeImageBuffer,
    tr_SetEnumValue,
    tr_SetIntValue,
    tr_SetFloatValue,
    tr_SetBoolValue,
    tr_GetIntValue,
    tr_ConvertPixelTypeEx,
};

static void testOpenGrabClose() {
    MockMvCamera_Reset();
    HikCamera_InjectMvsSdkForTesting(&kMockTable);

    aoi::HikCamera cam;
    CHECK(std::string(cam.name()) == "HikCamera");

    aoi::CameraConfig cfg;
    cfg.source = "gigE";
    cfg.ip = "192.168.1.100";
    cfg.width = 8;
    cfg.height = 8;

    CHECK(cam.open(cfg));
    CHECK(MockMvCamera_OpenCount() == 1);
    // open() now does StartGrabbing + clearRoi() (Stop+Start to clear sensor
    // persistent ROI), so StartGrabbingCount >= 2.
    CHECK(MockMvCamera_StartGrabbingCount() >= 2);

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
    HikCamera_InjectMvsSdkForTesting(&kMockTable);

    aoi::HikCamera cam;
    aoi::CameraConfig cfg;
    cfg.source = "gigE";
    CHECK(!cam.open(cfg));
}

static void testGrabReturnError() {
    MockMvCamera_Reset();
    HikCamera_InjectMvsSdkForTesting(&kMockTable);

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
    HikCamera_InjectMvsSdkForTesting(&kMockTable);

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


static void testSetCenteredRoi() {
    MockMvCamera_Reset();
    HikCamera_InjectMvsSdkForTesting(&kMockTable);

    aoi::HikCamera cam;
    aoi::CameraConfig cfg;
    cfg.source = "gigE";
    cfg.ip = "192.168.1.100";
    CHECK(cam.open(cfg));

    // 70% crop on 5472x3648. nInc=4 rounds Width 3830 -> 3828, Height 2552 stays.
    // Centered offset: x = (5472 - 3828) / 2 = 822 -> snapDown(822, 4) = 820
    //                  y = (3648 - 2552) / 2 = 548 -> snapDown(548, 4) = 548
    CHECK(cam.setCenteredRoi(3830, 2552));
    const auto r = cam.currentRoi();
    CHECK(r.w == 3828);
    CHECK(r.h == 2552);
    CHECK(r.x == 820);
    CHECK(r.y == 548);

    // 100% crop -> full sensor. 5472 / 4 * 4 = 5472, centered offset = 0.
    CHECK(cam.setCenteredRoi(5472, 3648));
    const auto r2 = cam.currentRoi();
    CHECK(r2.w == 5472);
    CHECK(r2.h == 3648);
    CHECK(r2.x == 0);
    CHECK(r2.y == 0);

    // 50% crop on 5472x3648. Width=2736 (aligned), Height=1824 (aligned).
    // Centered offset: x = (5472 - 2736) / 2 = 1368 (aligned)
    //                  y = (3648 - 1824) / 2 = 912 (aligned)
    CHECK(cam.setCenteredRoi(2736, 1824));
    const auto r3 = cam.currentRoi();
    CHECK(r3.w == 2736);
    CHECK(r3.h == 1824);
    CHECK(r3.x == 1368);
    CHECK(r3.y == 912);

    cam.close();
}
int main() {
    testOpenGrabClose();
    testNoDevicePath();
    testGrabReturnError();
    testSetRoiAndClear();
    testSetCenteredRoi();
    if (fails) {
        std::fprintf(stderr, "%d failure(s)\n", fails);
        return 1;
    }
    return 0;
}
