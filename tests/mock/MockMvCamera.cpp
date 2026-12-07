#include "MvCameraControl.h"
#include "MockMvCamera.h"

#include <atomic>
#include <cstdint>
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
int MV_CC_SetIntValue(void*, const char*, int) { return MV_OK; }

int MV_CC_ConvertPixelTypeEx(void*, MV_CC_PIXEL_CONVERT_PARAM_EX* p) {
    if (!p || !p->pSrcData || !p->pDstBuffer) return 1;
    const size_t bytes = p->nSrcDataLen;
    if (p->nDstBufferSize < bytes) return 2;
    std::memcpy(p->pDstBuffer, p->pSrcData, bytes);
    p->nDstLen = static_cast<unsigned int>(bytes);
    return MV_OK;
}
