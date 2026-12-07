#include "aoi/hal/HikCamera.h"

#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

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
    char be[32] = {};
    char le[32] = {};
    std::snprintf(be, sizeof(be), "%u.%u.%u.%u",
                  (gige.nCurrentIp >> 24) & 0xFF,
                  (gige.nCurrentIp >> 16) & 0xFF,
                  (gige.nCurrentIp >> 8)  & 0xFF,
                  (gige.nCurrentIp)       & 0xFF);
    std::snprintf(le, sizeof(le), "%u.%u.%u.%u",
                  (gige.nCurrentIp)       & 0xFF,
                  (gige.nCurrentIp >> 8)  & 0xFF,
                  (gige.nCurrentIp >> 16) & 0xFF,
                  (gige.nCurrentIp >> 24) & 0xFF);
    return wantIp == be || wantIp == le;
}

void logGigEDevice(const MV_CC_DEVICE_INFO* info, int index) {
    if (!info) return;
    if (info->nTLayerType != MV_GIGE_DEVICE) return;
    const auto& gige = info->SpecialInfo.stGigEInfo;
    char big[32] = {};
    char little[32] = {};
    std::snprintf(big, sizeof(big), "%u.%u.%u.%u",
                  (gige.nCurrentIp >> 24) & 0xFF,
                  (gige.nCurrentIp >> 16) & 0xFF,
                  (gige.nCurrentIp >> 8)  & 0xFF,
                  (gige.nCurrentIp)       & 0xFF);
    std::snprintf(little, sizeof(little), "%u.%u.%u.%u",
                  (gige.nCurrentIp)       & 0xFF,
                  (gige.nCurrentIp >> 8)  & 0xFF,
                  (gige.nCurrentIp >> 16) & 0xFF,
                  (gige.nCurrentIp >> 24) & 0xFF);
    std::fprintf(stderr,
        "[%s] device[%d] raw=0x%08x big-endian=%s little-endian=%s name='%s' serial='%s'\n",
        kName, index,
        static_cast<unsigned>(gige.nCurrentIp),
        big, little,
        gige.chUserDefinedName,
        gige.chSerialNumber);
}

bool setEnum(void* handle, const char* key, unsigned int value) {
    int ret = MV_CC_SetEnumValue(handle, key, value);
    if (ret != MV_OK) {
        std::fprintf(stderr, "[%s] setEnum(%s, %u) failed: 0x%x\n", kName, key, value, ret);
        return false;
    }
    return true;
}
bool setFloat(void* handle, const char* key, float value) {
    int ret = MV_CC_SetFloatValue(handle, key, value);
    if (ret != MV_OK) {
        std::fprintf(stderr, "[%s] setFloat(%s, %g) failed: 0x%x\n", kName, key, value, ret);
        return false;
    }
    return true;
}
bool setBool(void* handle, const char* key, bool value) {
    int ret = MV_CC_SetBoolValue(handle, key, value);
    if (ret != MV_OK) {
        std::fprintf(stderr, "[%s] setBool(%s, %d) failed: 0x%x\n", kName, key, value ? 1 : 0, ret);
        return false;
    }
    return true;
}
bool setInt(void* handle, const char* key, int value) {
    int ret = MV_CC_SetIntValue(handle, key, value);
    if (ret != MV_OK) {
        std::fprintf(stderr, "[%s] setInt(%s, %d) failed: 0x%x\n", kName, key, value, ret);
        return false;
    }
    return true;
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
        std::fprintf(stderr, "[%s] looking for GigE device with ip=%s, %u device(s) enumerated\n",
                     kName, cfg.ip.c_str(), deviceList.nDeviceNum);
        bool matched = false;
        for (unsigned i = 0; i < deviceList.nDeviceNum; ++i) {
            MV_CC_DEVICE_INFO* info = deviceList.pDeviceInfo[i];
            if (!info || info->nTLayerType != MV_GIGE_DEVICE) continue;
            logGigEDevice(info, static_cast<int>(i));
            if (gigeIpMatches(info->SpecialInfo.stGigEInfo, cfg.ip)) {
                deviceIdx = static_cast<int>(i);
                matched = true;
                break;
            }
        }
        if (!matched) {
            std::fprintf(stderr, "[%s] no GigE device matched ip=%s (check stderr above for actual IPs)\n",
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
#elif defined(AOI_MOCK_MODE)
    (void)cfg;
    grabbing_ = true;
    std::fprintf(stderr, "[%s] MOCK MODE - synthetic 1920x1080 frames\n", kName);
    AppLogger::instance().info(QString("[%1] MOCK MODE - synthetic frames").arg(kName));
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
    if (nRet != MV_OK) {
        std::fprintf(stderr, "[%s] MV_CC_GetImageBuffer failed: 0x%x (timeout=%d ms)\n",
                     kName, nRet, timeoutMs);
        return false;
    }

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

    static bool loggedFirst = false;
    if (!loggedFirst) {
        std::fprintf(stderr, "[%s] first frame: %dx%d pixelType=0x%x format=%d bytes=%zu\n",
                     kName, f.width, f.height,
                     static_cast<unsigned>(frame.stFrameInfo.enPixelType),
                     static_cast<int>(f.format), bytes);
        loggedFirst = true;
    }

    if (frame.stFrameInfo.enPixelType == PixelType_Gvsp_BayerRG8 ||
        frame.stFrameInfo.enPixelType == PixelType_Gvsp_BayerBG8 ||
        frame.stFrameInfo.enPixelType == PixelType_Gvsp_BayerGB8 ||
        frame.stFrameInfo.enPixelType == PixelType_Gvsp_BayerGR8) {
        const std::size_t dstSize = static_cast<std::size_t>(f.width) * static_cast<std::size_t>(f.height) * 3u;
        std::vector<std::uint8_t> bgr(dstSize);

        MV_CC_PIXEL_CONVERT_PARAM_EX cvt{};
        cvt.nWidth = static_cast<unsigned int>(f.width);
        cvt.nHeight = static_cast<unsigned int>(f.height);
        cvt.enSrcPixelType = frame.stFrameInfo.enPixelType;
        cvt.pSrcData = static_cast<unsigned char*>(frame.pBufAddr);
        cvt.nSrcDataLen = static_cast<unsigned int>(bytes);
        cvt.enDstPixelType = PixelType_Gvsp_BGR8_Packed;
        cvt.pDstBuffer = bgr.data();
        cvt.nDstLen = static_cast<unsigned int>(dstSize);
        cvt.nDstBufferSize = static_cast<unsigned int>(dstSize);

        const int cvtRet = MV_CC_ConvertPixelTypeEx(handle_, &cvt);
        if (cvtRet == MV_OK) {
            f.format = PixelFormat::Bgr8;
            f.channels = 3;
            f.stride = static_cast<std::size_t>(f.width) * 3u;
            f.data = std::move(bgr);
            std::fprintf(stderr, "[%s] Bayer->BGR conversion OK (size=%zu)\n", kName, dstSize);
        } else {
            std::fprintf(stderr, "[%s] MV_CC_ConvertPixelTypeEx failed: 0x%x (fallback to grayscale)\n",
                         kName, cvtRet);
        }
    }

    {
        const int freeRet = MV_CC_FreeImageBuffer(handle_, &frame);
        if (freeRet != MV_OK) logErr("MV_CC_FreeImageBuffer", freeRet);
    }

    out = std::move(f);
    return true;
#elif defined(AOI_MOCK_MODE)
    (void)timeoutMs;
    if (!grabbing_) return false;

    constexpr int W = 1920;
    constexpr int H = 1080;
    static std::uint64_t mockId = 0;

    Frame f;
    f.width  = W;
    f.height = H;
    f.format = PixelFormat::Bgr8;
    f.channels = 3;
    f.stride  = static_cast<std::size_t>(W) * 3u;
    f.frameId = ++mockId;
    f.data.resize(static_cast<std::size_t>(W) * H * 3u);

    const auto t = static_cast<int>(QDateTime::currentMSecsSinceEpoch() / 50);
    for (int y = 0; y < H; ++y) {
        const uint8_t gv = static_cast<uint8_t>((y * 200) / H);
        for (int x = 0; x < W; ++x) {
            const auto idx = (static_cast<std::size_t>(y) * W + x) * 3u;
            f.data[idx + 0] = static_cast<uint8_t>((x * 255) / W);
            f.data[idx + 1] = gv;
            f.data[idx + 2] = static_cast<uint8_t>(((x + t) * 255) / (W + 64));
        }
    }
    if (mockId == 1) {
        std::fprintf(stderr, "[%s] MOCK first frame: %dx%d BGR\n", kName, W, H);
    }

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
            const int r = MV_CC_StopGrabbing(handle_);
            if (r != MV_OK) logErr("MV_CC_StopGrabbing", r);
            grabbing_ = false;
        }
        const int r1 = MV_CC_CloseDevice(handle_);
        if (r1 != MV_OK) logErr("MV_CC_CloseDevice", r1);
        const int r2 = MV_CC_DestroyHandle(handle_);
        if (r2 != MV_OK) logErr("MV_CC_DestroyHandle", r2);
        handle_ = nullptr;
    }
    const int r3 = MV_CC_Finalize();
    if (r3 != MV_OK) logErr("MV_CC_Finalize", r3);
#elif defined(AOI_MOCK_MODE)
    grabbing_ = false;
#else
    handle_ = nullptr;
    grabbing_ = false;
#endif
}

} // namespace aoi
