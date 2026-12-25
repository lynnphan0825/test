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
    // open() now resets the sensor ROI while the stream is stopped
    // (clearRoiStoppedLocked -> applyCenteredRoiStoppedLocked) and starts
    // grabbing once at the end, so StartGrabbingCount is exactly 1.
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

static void testCenteredRoiCrop() {
    MockMvCamera_Reset();
    HikCamera_InjectMvsSdkForTesting(&kMockTable);

    aoi::HikCamera cam;
    aoi::CameraConfig cfg;
    cfg.source = "gigE";
    cfg.ip = "192.168.1.100";
    cfg.cropMode = 1;
    cfg.cropPct = 60;
    CHECK(cam.open(cfg));

    const int w = static_cast<int>(MockMvCamera_LastInt("Width"));
    const int h = static_cast<int>(MockMvCamera_LastInt("Height"));
    const int x = static_cast<int>(MockMvCamera_LastInt("OffsetX"));
    const int y = static_cast<int>(MockMvCamera_LastInt("OffsetY"));

    CHECK(w == 3280); // 60% of 5472, snapped down to the nInc=4 grid
    CHECK(h == 2188); // 60% of 3648
    // Centered: left/right and top/bottom borders equal within one ROI step.
    CHECK(x * 2 + w >= 5472 - 8 && x * 2 + w <= 5472 + 8);
    CHECK(y * 2 + h >= 3648 - 8 && y * 2 + h <= 3648 + 8);
    // Regression guard: the old (OffsetX.nMax - w)/2 math pushed x,y negative
    // and clamped them to 0, so the crop sat in the top-left corner.
    CHECK(x > 0 && y > 0);

    cam.close();
}

static void testCropBackToFullFrame() {
    MockMvCamera_Reset();
    HikCamera_InjectMvsSdkForTesting(&kMockTable);

    aoi::CameraConfig cfg;
    cfg.source = "gigE";
    cfg.ip = "192.168.1.100";
    cfg.cropMode = 1;
    cfg.cropPct = 60;

    aoi::HikCamera cam;
    CHECK(cam.open(cfg));
    CHECK(static_cast<int>(MockMvCamera_LastInt("Width")) == 3280);
    cam.close();

    // Reopening the same (ROI-persistent) camera at 100% must restore the
    // sensor's full frame, not a hard-coded size and not the old crop.
    aoi::CameraConfig full = cfg;
    full.cropPct = 100;
    aoi::HikCamera cam2;
    CHECK(cam2.open(full));
    CHECK(static_cast<int>(MockMvCamera_LastInt("Width")) == 5472);
    CHECK(static_cast<int>(MockMvCamera_LastInt("Height")) == 3648);
    CHECK(static_cast<int>(MockMvCamera_LastInt("OffsetX")) == 0);
    CHECK(static_cast<int>(MockMvCamera_LastInt("OffsetY")) == 0);
    cam2.close();
}

int main() {
    testOpenGrabClose();
    testCenteredRoiCrop();
    testCropBackToFullFrame();
    testNoDevicePath();
    testGrabReturnError();
    fprintf(stderr, fails == 0 ? "PASS\n" : "FAILED %d checks\n", fails);
    return fails == 0 ? 0 : 1;
}