// Mock MVS SDK header for compile-time verification of HikCamera.cpp.
//
// NOT a runtime substitute. Provides only the type and function declarations
// HikCamera.cpp uses; bodies throw/return dummy values so the file links
// against a stub implementation in mock/MockMvCamera.cpp.
//
// Used by tests/verify_hikcamera_compiles.cpp to catch syntax errors in
// hal/src/HikCamera.cpp without requiring a real Hikrobot MVS SDK install.

#pragma once

#include <cstddef>
#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

constexpr unsigned int MV_OK = 0;
typedef unsigned int MvGvspPixelType;
constexpr unsigned int MV_GIGE_DEVICE = 1u << 0;
constexpr unsigned int MV_USB_DEVICE   = 1u << 1;
constexpr unsigned int MV_ACCESS_Exclusive = 1;

constexpr unsigned int PixelType_Gvsp_Mono8    = 0x01080001;
constexpr unsigned int PixelType_Gvsp_BayerBG8 = 0x0108000B;
constexpr unsigned int PixelType_Gvsp_BayerGB8 = 0x0108000A;
constexpr unsigned int PixelType_Gvsp_BayerGR8 = 0x01080009;
constexpr unsigned int PixelType_Gvsp_BayerRG8 = 0x01080008;
constexpr unsigned int PixelType_Gvsp_BGR8_Packed = 0x02180015;

typedef struct {
    unsigned int nFrameLen;
    unsigned int nFrameNum;
    unsigned int nWidth;
    unsigned int nHeight;
    unsigned int enPixelType;
    unsigned int nLostPacket;
    unsigned int nReserved;
} MV_FRAME_OUT_INFO_EX;

typedef struct {
    void* pBufAddr;
    MV_FRAME_OUT_INFO_EX stFrameInfo;
} MV_FRAME_OUT;

typedef struct {
    unsigned int nCurrentIp;
    unsigned int nDefaultIp;
    unsigned int nReserved[6];
    char         chUserDefinedName[16];
    char         chSerialNumber[16];
    char         chModelName[32];
    char         chReserved[256];
} MV_GIGE_DEVICE_INFO;

typedef struct {
    unsigned int nTLayerType;
    unsigned int nReserved;
    union {
        MV_GIGE_DEVICE_INFO stGigEInfo;
        char chReserved[512];
    } SpecialInfo;
} MV_CC_DEVICE_INFO;

typedef struct {
    unsigned int nDeviceNum;
    unsigned int nReserved;
    MV_CC_DEVICE_INFO* pDeviceInfo[256];
} MV_CC_DEVICE_INFO_LIST;

int  MV_CC_Initialize();
int  MV_CC_Finalize();
int  MV_CC_EnumDevices(unsigned int enumTpye, MV_CC_DEVICE_INFO_LIST* pstDevList);
int  MV_CC_CreateHandle(void** handle, const MV_CC_DEVICE_INFO* pstDevInfo);
int  MV_CC_DestroyHandle(void* handle);
int  MV_CC_OpenDevice(void* handle, unsigned int nAccessMode, unsigned short nSwitchoverKey);
int  MV_CC_CloseDevice(void* handle);
int  MV_CC_StartGrabbing(void* handle);
int  MV_CC_StopGrabbing(void* handle);
int  MV_CC_GetImageBuffer(void* handle, MV_FRAME_OUT* pstFrame, int nMsec);
int  MV_CC_FreeImageBuffer(void* handle, MV_FRAME_OUT* pstFrame);
int  MV_CC_SetEnumValue(void* handle, const char* strKey, unsigned int nValue);
int  MV_CC_SetFloatValue(void* handle, const char* strKey, float fValue);
int  MV_CC_SetBoolValue(void* handle, const char* strKey, bool bValue);
int  MV_CC_SetIntValue(void* handle, const char* strKey, int nValue);
int  MV_CC_SetIntValueEx(void* handle, const char* strKey, int64_t nValue);

typedef struct {
    unsigned int  nCurValue;
    unsigned int  nMax;
    unsigned int  nMin;
    unsigned int  nInc;
    unsigned int  nReserved[4];
} MVCC_INTVALUE;

typedef struct {
    int64_t       nCurValue;
    int64_t       nMax;
    int64_t       nMin;
    int64_t       nInc;
    unsigned int  nReserved[16];
} MVCC_INTVALUE_EX;

int  MV_CC_GetIntValue(void* handle, const char* strKey, MVCC_INTVALUE* pstValue);
int  MV_CC_GetIntValueEx(void* handle, const char* strKey, MVCC_INTVALUE_EX* pstValue);

#define MV_ACQ_MODE_CONTINUOUS      2
#define MV_BALANCEWHITE_AUTO_OFF    0
#define MV_BALANCEWHITE_AUTO_ONCE   2

typedef struct {
    unsigned int nWidth;
    unsigned int nHeight;
    unsigned int enSrcPixelType;
    unsigned char* pSrcData;
    unsigned int nSrcDataLen;
    unsigned int enDstPixelType;
    unsigned char* pDstBuffer;
    unsigned int nDstLen;
    unsigned int nDstBufferSize;
    unsigned int nRes[4];
} MV_CC_PIXEL_CONVERT_PARAM_EX;

int MV_CC_ConvertPixelTypeEx(void* handle, MV_CC_PIXEL_CONVERT_PARAM_EX* pstCvtParam);

#ifdef __cplusplus
}
#endif
