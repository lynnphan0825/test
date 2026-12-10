#include "MvCameraControl.h"
#include "MockMvCamera.h"

#include <atomic>
#include <cstdint>
#include <cstring>
#include <cstdio>

namespace {

struct MockState {
    std::atomic<int> initCount{0};
    std::atomic<int> enumCount{0};
    std::atomic<int> openCount{0};
    std::atomic<int> closeCount{0};
    std::atomic<int> startGrabbingCount{0};
    std::atomic<int> stopGrabbingCount{0};
    std::atomic<int> createHandleCount{0};
    std::atomic<int> destroyHandleCount{0};
    std::atomic<unsigned int> frameNum{0};
    std::atomic<bool> grabbing{false};

    std::uint8_t fakeFrame[64];
    bool hasDevice = true;
    int  grabReturn = MV_OK;
};

MockState& state() {
    static MockState s;
    s.fakeFrame[0] = 0xDE; s.fakeFrame[1] = 0xAD; s.fakeFrame[2] = 0xBE; s.fakeFrame[3] = 0xEF;
    return s;
}


// MV-CS200-10GC sensor (modeled in the mock). WidthMax/HeightMax are the
// fixed full-frame bounds the real camera reports. Width/Height/OffsetX/
// OffsetY have nInc=4 - the real sensor rounds writes down to the nearest
// multiple of nInc. The mock applies the same rounding in MV_CC_SetIntValue
// so reading back via MV_CC_GetIntValue returns the actual applied value,
// not the requested one. This is what causes the off-center crop bug
// against a naive (width, offsetX) = (cropPct * max, (max - w)/2) write.
constexpr unsigned int kMaxW = 5472;
constexpr unsigned int kMaxH = 3648;
constexpr unsigned int kMinW = 1280;
constexpr unsigned int kMinH = 720;
constexpr unsigned int kInc  = 4;

static unsigned int incForKey(const char* key) {
    if (!key) return 1;
    if (std::strcmp(key, "Width") == 0)   return kInc;
    if (std::strcmp(key, "Height") == 0)  return kInc;
    if (std::strcmp(key, "OffsetX") == 0) return kInc;
    if (std::strcmp(key, "OffsetY") == 0) return kInc;
    return 1;
}

static unsigned int snapDown(unsigned int v, unsigned int inc) {
    if (inc <= 1) return v;
    return (v / inc) * inc;
}
static unsigned int g_lastWidth = 0;
static unsigned int g_lastHeight = 0;
static unsigned int g_lastOffsetX = 0;
static unsigned int g_lastOffsetY = 0;

}

void MockMvCamera_Reset() {
    auto& s = state();
    s.initCount = 0; s.enumCount = 0; s.openCount = 0;
    s.closeCount = 0; s.startGrabbingCount = 0; s.stopGrabbingCount = 0;
    s.createHandleCount = 0; s.destroyHandleCount = 0;
    s.frameNum = 0; s.grabbing = false;
    s.hasDevice = true; s.grabReturn = MV_OK;
}

int MockMvCamera_OpenCount() { return state().openCount; }
int MockMvCamera_StartGrabbingCount() { return state().startGrabbingCount; }
int MockMvCamera_FrameCount() { return static_cast<int>(state().frameNum); }

void MockMvCamera_SetHasDevice(bool v) { state().hasDevice = v; }
void MockMvCamera_SetGrabReturn(int rc) { state().grabReturn = rc; }

int  MV_CC_Initialize() { state().initCount++; return MV_OK; }
int  MV_CC_Finalize()   { return MV_OK; }

int MV_CC_EnumDevices(unsigned int enumMask, MV_CC_DEVICE_INFO_LIST* pst) {
    state().enumCount++;
    if (!pst) return MV_OK;
    if (!state().hasDevice || !(enumMask & MV_GIGE_DEVICE)) {
        pst->nDeviceNum = 0;
        return MV_OK;
    }
    static MV_CC_DEVICE_INFO dev;
    dev.nTLayerType = MV_GIGE_DEVICE;
    dev.SpecialInfo.stGigEInfo.nCurrentIp = 0xC0A80164; // 192.168.1.100
    pst->pDeviceInfo[0] = &dev;
    pst->nDeviceNum = 1;
    return MV_OK;
}

int MV_CC_CreateHandle(void** handle, const MV_CC_DEVICE_INFO*) {
    if (handle) *handle = reinterpret_cast<void*>(0x1);
    state().createHandleCount++;
    return MV_OK;
}

int MV_CC_DestroyHandle(void*) {
    state().destroyHandleCount++;
    return MV_OK;
}

int MV_CC_OpenDevice(void*, unsigned int, unsigned short) {
    state().openCount++;
    return MV_OK;
}

int MV_CC_CloseDevice(void*) {
    state().closeCount++;
    return MV_OK;
}

int MV_CC_StartGrabbing(void*) {
    state().startGrabbingCount++;
    state().grabbing = true;
    return MV_OK;
}

int MV_CC_StopGrabbing(void*) {
    state().stopGrabbingCount++;
    state().grabbing = false;
    return MV_OK;
}

int MV_CC_GetImageBuffer(void*, MV_FRAME_OUT* pst, int) {
    if (!state().grabbing) return 1;
    if (pst) {
        pst->pBufAddr = state().fakeFrame;
        pst->stFrameInfo.nWidth = 8;
        pst->stFrameInfo.nHeight = 8;
        pst->stFrameInfo.nFrameLen = sizeof(state().fakeFrame);
        pst->stFrameInfo.enPixelType = PixelType_Gvsp_Mono8;
        pst->stFrameInfo.nFrameNum = state().frameNum++;
    }
    return state().grabReturn;
}

int MV_CC_FreeImageBuffer(void*, MV_FRAME_OUT*) { return MV_OK; }

int MV_CC_SetEnumValue(void*, const char*, unsigned int) { return MV_OK; }
int MV_CC_SetFloatValue(void*, const char*, float) { return MV_OK; }
int MV_CC_SetBoolValue(void*, const char*, bool) { return MV_OK; }
int MV_CC_SetIntValue(void*, const char* key, int v) {
    const unsigned int snapped = snapDown(static_cast<unsigned int>(v), incForKey(key));
    MockMvCamera_RecordLastInt(key, snapped);
    return MV_OK;
}
int MV_CC_SetIntValueEx(void*, const char*, int64_t) { return MV_OK; }
int MV_CC_GetIntValue(void*, const char* key, MVCC_INTVALUE* p) {
    if (!p) return 1;
    for (int i = 0; i < 4; ++i) p->nReserved[i] = 0;
    if (std::strcmp(key, "WidthMax") == 0) {
        p->nCurValue = kMaxW; p->nMax = kMaxW; p->nMin = kMinW; p->nInc = 1;
    } else if (std::strcmp(key, "HeightMax") == 0) {
        p->nCurValue = kMaxH; p->nMax = kMaxH; p->nMin = kMinH; p->nInc = 1;
    } else {
        p->nCurValue = MockMvCamera_LastInt(key);
        if (std::strcmp(key, "Width") == 0 ||
            std::strcmp(key, "Height") == 0) {
            const bool isW = (key[0] == 'W');
            p->nMax = isW ? kMaxW : kMaxH;
            p->nMin = isW ? kMinW : kMinH;
        } else {
            p->nMax = 4096;
            p->nMin = 0;
        }
        p->nInc = kInc;
    }
    return MV_OK;
}

void MockMvCamera_RecordLastInt(const char* key, unsigned int value) {
    if (!key) return;
    if (std::strcmp(key, "Width") == 0)       MockMvCamera_SetLastInt("Width", value);
    else if (std::strcmp(key, "Height") == 0) MockMvCamera_SetLastInt("Height", value);
    else if (std::strcmp(key, "OffsetX") == 0) MockMvCamera_SetLastInt("OffsetX", value);
    else if (std::strcmp(key, "OffsetY") == 0) MockMvCamera_SetLastInt("OffsetY", value);
}
int MV_CC_GetIntValueEx(void*, const char*, MVCC_INTVALUE_EX* p) {
    if (!p) return 1;
    p->nCurValue = 0; p->nMax = 10000; p->nMin = 0; p->nInc = 1;
    for (int i = 0; i < 16; ++i) p->nReserved[i] = 0;
    return MV_OK;
}

int MV_CC_ConvertPixelTypeEx(void*, MV_CC_PIXEL_CONVERT_PARAM_EX* p) {
    if (!p || !p->pSrcData || !p->pDstBuffer) return 1;
    const size_t bytes = p->nSrcDataLen;
    if (p->nDstBufferSize < bytes) return 2;
    std::memcpy(p->pDstBuffer, p->pSrcData, bytes);
    p->nDstLen = static_cast<unsigned int>(bytes);
    return MV_OK;
}

unsigned int MockMvCamera_LastInt(const char* key) {
    if (!key) return 0;
    if (std::strcmp(key, "Width") == 0)   return g_lastWidth;
    if (std::strcmp(key, "Height") == 0)  return g_lastHeight;
    if (std::strcmp(key, "OffsetX") == 0) return g_lastOffsetX;
    if (std::strcmp(key, "OffsetY") == 0) return g_lastOffsetY;
    return 0;
}

void MockMvCamera_SetLastInt(const char* key, unsigned int value) {
    if (!key) return;
    if (std::strcmp(key, "Width") == 0)       g_lastWidth = value;
    else if (std::strcmp(key, "Height") == 0) g_lastHeight = value;
    else if (std::strcmp(key, "OffsetX") == 0) g_lastOffsetX = value;
    else if (std::strcmp(key, "OffsetY") == 0) g_lastOffsetY = value;
}