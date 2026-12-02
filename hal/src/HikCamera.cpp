#include "aoi/hal/HikCamera.h"

#include <cstdio>
#include <cstring>
#include <utility>

#ifdef AOI_WITH_HIKROBOT
#include "MvCameraControl.h"
#endif

namespace aoi {

namespace {

constexpr const char* kName = "HikCamera";

#ifdef AOI_WITH_HIKROBOT

PixelFormat toPixelFormat(unsigned int mvPixelType) {
    switch (mvPixelType) {
        case PixelType_Gvsp_Mono8:
            return PixelFormat::Mono8;
        case PixelType_Gvsp_BayerBG8:
        case PixelType_Gvsp_BayerGB8:
        case PixelType_Gvsp_BayerGR8:
        case PixelType_Gvsp_BayerRG8:
            return PixelFormat::BayerBG8;
        case PixelType_Gvsp_BGR8_Packed:
            return PixelFormat::Bgr8;
        default:
            return PixelFormat::Mono8;
    }
}

int channelsFor(PixelFormat fmt) {
    return (fmt == PixelFormat::Bgr8) ? 3 : 1;
}

bool gigeIpMatches(const MV_GIGE_DEVICE_INFO& gige, const std::string& wantIp) {
    if (wantIp.empty()) return true;
    char actual[32] = {};
    std::snprintf(actual, sizeof(actual), "%u.%u.%u.%u",
                  (gige.nCurrentIp >> 24) & 0xFF,
                  (gige.nCurrentIp >> 16) & 0xFF,
                  (gige.nCurrentIp >> 8)  & 0xFF,
                  (gige.nCurrentIp)       & 0xFF);
    return wantIp == actual;
}

bool setEnum(void* handle, const char* key, unsigned int value) {
    return MV_CC_SetEnumValue(handle, key, value) == MV_OK;
}
bool setFloat(void* handle, const char* key, float value) {
    return MV_CC_SetFloatValue(handle, key, value) == MV_OK;
}
bool setBool(void* handle, const char* key, bool value) {
    return MV_CC_SetBoolValue(handle, key, value) == MV_OK;
}
bool setInt(void* handle, const char* key, int value) {
    return MV_CC_SetIntValue(handle, key, value) == MV_OK;
}

void logErr(const char* what, int ret) {
    std::fprintf(stderr, "[%s] %s failed: 0x%x\n", kName, what, ret);
}

#endif // AOI_WITH_HIKROBOT

} // namespace

HikCamera::HikCamera() = default;

HikCamera::~HikCamera() { close(); }

bool HikCamera::open(const CameraConfig& cfg) {
    close();

#ifdef AOI_WITH_HIKROBOT
    int nRet = MV_CC_Initialize();
    if (nRet != MV_OK) { logErr("MV_CC_Initialize", nRet); return false; }

    unsigned int enumMask = MV_GIGE_DEVICE;
    if (cfg.source == "usb3" || cfg.source == "usb") enumMask = MV_USB_DEVICE;
    else if (cfg.source == "gige" || cfg.source.empty()) enumMask = MV_GIGE_DEVICE;
    else enumMask = MV_GIGE_DEVICE | MV_USB_DEVICE;

    MV_CC_DEVICE_INFO_LIST deviceList{};
    nRet = MV_CC_EnumDevices(enumMask, &deviceList);
    if (nRet != MV_OK) {
        logErr("MV_CC_EnumDevices", nRet);
        MV_CC_Finalize();
        return false;
    }
    if (deviceList.nDeviceNum == 0) {
        std::fprintf(stderr, "[%s] no devices found (mask=0x%x)\n", kName, enumMask);
        MV_CC_Finalize();
        return false;
    }

    int deviceIdx = 0;
    if ((enumMask & MV_GIGE_DEVICE) && !cfg.ip.empty()) {
        bool matched = false;
        for (unsigned i = 0; i < deviceList.nDeviceNum; ++i) {
            MV_CC_DEVICE_INFO* info = deviceList.pDeviceInfo[i];
            if (!info || info->nTLayerType != MV_GIGE_DEVICE) continue;
            if (gigeIpMatches(info->SpecialInfo.stGigEInfo, cfg.ip)) {
                deviceIdx = static_cast<int>(i);
                matched = true;
                break;
            }
        }
        if (!matched) {
            std::fprintf(stderr, "[%s] no GigE device matched ip=%s\n",
                         kName, cfg.ip.c_str());
            MV_CC_Finalize();
            return false;
        }
    }

    MV_CC_DEVICE_INFO* pInfo = deviceList.pDeviceInfo[deviceIdx];
    nRet = MV_CC_CreateHandle(&handle_, pInfo);
    if (nRet != MV_OK) {
        logErr("MV_CC_CreateHandle", nRet);
        MV_CC_Finalize();
        return false;
    }

    nRet = MV_CC_OpenDevice(handle_, MV_ACCESS_Exclusive, 0);
    if (nRet != MV_OK) {
        logErr("MV_CC_OpenDevice", nRet);
        MV_CC_DestroyHandle(handle_);
        handle_ = nullptr;
        MV_CC_Finalize();
        return false;
    }

    // Best-effort feature tuning. SDK returns MV_OK or warning; do not fail open() on these.
    setEnum(handle_, "TriggerMode", 0);                 // continuous (no external trigger)
    setBool(handle_, "AcquisitionFrameRateEnable", cfg.frameRateEnabled);
    if (cfg.frameRateEnabled && cfg.frameRateFps > 0.0f) {
        setFloat(handle_, "AcquisitionFrameRate", cfg.frameRateFps);
    }
    if (cfg.exposureUs > 0) {
        setFloat(handle_, "ExposureTime", static_cast<float>(cfg.exposureUs));
    }
    if (cfg.gainDb > 0) {
        setFloat(handle_, "Gain", static_cast<float>(cfg.gainDb));
    }
    if (cfg.blackLevel != 0) {
        setInt(handle_, "BlackLevel", cfg.blackLevel);
    }

    nRet = MV_CC_StartGrabbing(handle_);
    if (nRet != MV_OK) {
        logErr("MV_CC_StartGrabbing", nRet);
        MV_CC_CloseDevice(handle_);
        MV_CC_DestroyHandle(handle_);
        handle_ = nullptr;
        MV_CC_Finalize();
        return false;
    }

    grabbing_ = true;
    return true;
#else
    (void)cfg;
    std::fprintf(stderr, "[%s] built without AOI_WITH_HIKROBOT; install MVS SDK and rebuild.\n", kName);
    return false;
#endif
}

bool HikCamera::grab(Frame& out, int timeoutMs) {
#ifdef AOI_WITH_HIKROBOT
    if (!handle_ || !grabbing_) return false;

    MV_FRAME_OUT frame{};
    int nRet = MV_CC_GetImageBuffer(handle_, &frame, timeoutMs);
    if (nRet != MV_OK) return false;

    Frame f;
    f.width  = static_cast<int>(frame.stFrameInfo.nWidth);
    f.height = static_cast<int>(frame.stFrameInfo.nHeight);
    f.format = toPixelFormat(frame.stFrameInfo.enPixelType);
    f.channels = channelsFor(f.format);
    f.stride = static_cast<std::size_t>(f.width) * static_cast<std::size_t>(f.channels);
    f.frameId = frame.stFrameInfo.nFrameNum;
    const auto bytes = static_cast<std::size_t>(frame.stFrameInfo.nFrameLen);
    const auto* src = static_cast<std::uint8_t*>(frame.pBufAddr);
    f.data.assign(src, src + bytes);

    MV_CC_FreeImageBuffer(handle_, &frame);

    out = std::move(f);
    return true;
#else
    (void)out;
    (void)timeoutMs;
    return false;
#endif
}

void HikCamera::close() {
#ifdef AOI_WITH_HIKROBOT
    if (handle_) {
        if (grabbing_) {
            MV_CC_StopGrabbing(handle_);
            grabbing_ = false;
        }
        MV_CC_CloseDevice(handle_);
        MV_CC_DestroyHandle(handle_);
        handle_ = nullptr;
    }
    MV_CC_Finalize();
#else
    handle_ = nullptr;
    grabbing_ = false;
#endif
}

} // namespace aoi
