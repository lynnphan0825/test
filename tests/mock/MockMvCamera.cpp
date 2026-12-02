// Mock implementation of MVS SDK functions for HikCamera compile verification.
// Link-only: provides symbol bodies so HikCamera.cpp builds when linked against
// the mock header instead of the real MvCameraControl.lib.

#include "MvCameraControl.h"

#include <cstdio>

int  MV_CC_Initialize() { return MV_OK; }
int  MV_CC_Finalize()   { return MV_OK; }

int MV_CC_EnumDevices(unsigned int, MV_CC_DEVICE_INFO_LIST* pst) {
    if (pst) pst->nDeviceNum = 0;
    return MV_OK;
}

int MV_CC_CreateHandle(void** handle, const MV_CC_DEVICE_INFO*) {
    if (handle) *handle = reinterpret_cast<void*>(0x1);
    return MV_OK;
}

int MV_CC_DestroyHandle(void*) { return MV_OK; }

int MV_CC_OpenDevice(void*, unsigned int, unsigned short)  { return MV_OK; }
int MV_CC_CloseDevice(void*)                              { return MV_OK; }
int MV_CC_StartGrabbing(void*)                             { return MV_OK; }
int MV_CC_StopGrabbing(void*)                              { return MV_OK; }

int MV_CC_GetImageBuffer(void*, MV_FRAME_OUT* pst, int) {
    if (pst) {
        pst->pBufAddr = nullptr;
        pst->stFrameInfo = MV_FRAME_OUT_INFO_EX{};
    }
    return MV_OK;
}

int MV_CC_FreeImageBuffer(void*, MV_FRAME_OUT*) { return MV_OK; }

int MV_CC_SetEnumValue(void*, const char*, unsigned int) {
    std::fprintf(stderr, "[mock] MV_CC_SetEnumValue\n");
    return MV_OK;
}
int MV_CC_SetFloatValue(void*, const char*, float) {
    std::fprintf(stderr, "[mock] MV_CC_SetFloatValue\n");
    return MV_OK;
}
int MV_CC_SetBoolValue(void*, const char*, bool) {
    std::fprintf(stderr, "[mock] MV_CC_SetBoolValue\n");
    return MV_OK;
}
int MV_CC_SetIntValue(void*, const char*, int) {
    std::fprintf(stderr, "[mock] MV_CC_SetIntValue\n");
    return MV_OK;
}
