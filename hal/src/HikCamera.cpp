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

bool readRoi(void* handle, HikCamera::RoiRect& out) {
    MVCC_INTVALUE v{};
    if (MV_CC_GetIntValue(handle, "Width",  &v) != MV_OK) return false;
    out.w = static_cast<int>(v.nCurValue);
    if (MV_CC_GetIntValue(handle, "Height", &v) != MV_OK) return false;
    out.h = static_cast<int>(v.nCurValue);
    if (MV_CC_GetIntValue(handle, "OffsetX", &v) != MV_OK) return false;
    out.x = static_cast<int>(v.nCurValue);
    if (MV_CC_GetIntValue(handle, "OffsetY", &v) != MV_OK) return false;
    out.y = static_cast<int>(v.nCurValue);
    return true;
}

#endif

}

HikCamera::HikCamera() = default;

HikCamera::~HikCamera() { close(); }

void HikCamera::setLastError(const char* what, int ret) {
    char buf[160];
    std::snprintf(buf, sizeof(buf), "[HikCamera] %s failed: 0x%x", what, ret);
    lastError_ = buf;
}

void HikCamera::setLastError(const std::string& msg) {
    lastError_ = msg;
}

bool HikCamera::open(const CameraConfig& cfg) {
    close();
    lastError_.clear();

#ifdef AOI_WITH_HIKROBOT
    int nRet = MV_CC_Initialize();
    if (nRet != MV_OK) {
        setLastError("MV_CC_Initialize", nRet);
        logErr("MV_CC_Initialize", nRet);
        return false;
    }

    unsigned int enumMask = MV_GIGE_DEVICE;
    if (cfg.source == "usb3" || cfg.source == "usb") enumMask = MV_USB_DEVICE;
    else if (cfg.source == "gige" || cfg.source.empty()) enumMask = MV_GIGE_DEVICE;
    else enumMask = MV_GIGE_DEVICE | MV_USB_DEVICE;

    MV_CC_DEVICE_INFO_LIST deviceList{};
    nRet = MV_CC_EnumDevices(enumMask, &deviceList);
    if (nRet != MV_OK) {
        setLastError("MV_CC_EnumDevices", nRet);
        logErr("MV_CC_EnumDevices", nRet);
        MV_CC_Finalize();
        return false;
    }
    if (deviceList.nDeviceNum == 0) {
        const char* maskName = (enumMask == MV_USB_DEVICE) ? "USB"
                              : (enumMask == MV_GIGE_DEVICE) ? "GigE"
                              : "GigE+USB";
        setLastError(std::string("no devices found (searched: ") + std::string(maskName) + ")");
        std::fprintf(stderr, "[%s] no devices found (mask=0x%x)\n", kName, enumMask);
        MV_CC_Finalize();
        return false;
    }

    int deviceIdx = 0;
    if ((enumMask & MV_GIGE_DEVICE) && !cfg.ip.empty()) {
        std::fprintf(stderr, "[%s] looking for GigE device with ip=%s, %u device(s) enumerated\n",
                     kName, cfg.ip.c_str(), deviceList.nDeviceNum);
        bool matched = false;
        std::vector<std::string> ipsFound;
        for (unsigned i = 0; i < deviceList.nDeviceNum; ++i) {
            MV_CC_DEVICE_INFO* info = deviceList.pDeviceInfo[i];
            if (!info || info->nTLayerType != MV_GIGE_DEVICE) continue;
            logGigEDevice(info, static_cast<int>(i));
            const auto& gige = info->SpecialInfo.stGigEInfo;
            char ipstr[32];
            std::snprintf(ipstr, sizeof(ipstr), "%u.%u.%u.%u",
                          (gige.nCurrentIp >> 24) & 0xFF,
                          (gige.nCurrentIp >> 16) & 0xFF,
                          (gige.nCurrentIp >> 8)  & 0xFF,
                          (gige.nCurrentIp)       & 0xFF);
            ipsFound.push_back(ipstr);
            if (gigeIpMatches(gige, cfg.ip)) {
                deviceIdx = static_cast<int>(i);
                matched = true;
                break;
            }
        }
        if (!matched) {
            setLastError(std::string("no GigE device at IP ") + cfg.ip + " (found: " + [&]() { std::string s; for (size_t i = 0; i < ipsFound.size(); ++i) { if (i) s += ", "; s += ipsFound[i]; } return s; }() + ")");
            std::fprintf(stderr, "[%s] no GigE device matched ip=%s\n", kName, cfg.ip.c_str());
            MV_CC_Finalize();
            return false;
        }
    }

    MV_CC_DEVICE_INFO* pInfo = deviceList.pDeviceInfo[deviceIdx];
    nRet = MV_CC_CreateHandle(&handle_, pInfo);
    if (nRet != MV_OK) {
        setLastError("MV_CC_CreateHandle", nRet);
        logErr("MV_CC_CreateHandle", nRet);
        MV_CC_Finalize();
        return false;
    }

    nRet = MV_CC_OpenDevice(handle_, MV_ACCESS_Exclusive, 0);
    if (nRet != MV_OK) {
        setLastError("MV_CC_OpenDevice (check MVS driver / USB3 vision cable)", nRet);
        logErr("MV_CC_OpenDevice", nRet);
        MV_CC_DestroyHandle(handle_);
        handle_ = nullptr;
        MV_CC_Finalize();
        return false;
    }

    setEnum(handle_, "TriggerMode", 0);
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
        setLastError("MV_CC_StartGrabbing", nRet);
        logErr("MV_CC_StartGrabbing", nRet);
        MV_CC_CloseDevice(handle_);
        MV_CC_DestroyHandle(handle_);
        handle_ = nullptr;
        MV_CC_Finalize();
        return false;
    }

    grabbing_ = true;

    if (cfg.cropMode == 1 && cfg.cropPct > 0 && cfg.cropPct < 100) {
        MVCC_INTVALUE maxW{}, maxH{};
        if (MV_CC_GetIntValue(handle_, "WidthMax",  &maxW) == MV_OK &&
            MV_CC_GetIntValue(handle_, "HeightMax", &maxH) == MV_OK) {
            const int w = static_cast<int>(maxW.nCurValue) * cfg.cropPct / 100;
            const int h = static_cast<int>(maxH.nCurValue) * cfg.cropPct / 100;
            const int x = (static_cast<int>(maxW.nCurValue) - w) / 2;
            const int y = (static_cast<int>(maxH.nCurValue) - h) / 2;
            setRoi(x, y, w, h);
        } else {
            std::fprintf(stderr, "[%s] could not query sensor max for ROI; skipping\n", kName);
        }
    }
    return true;
#elif defined(AOI_MOCK_MODE)
    (void)cfg;
    grabbing_ = true;
    if (cfg.cropMode == 2 && cfg.cropPct > 0 && cfg.cropPct < 100) {
        constexpr int mockW = 1920;
        constexpr int mockH = 1080;
        const int w = mockW * cfg.cropPct / 100;
        const int h = mockH * cfg.cropPct / 100;
        const int x = (mockW - w) / 2;
        const int y = (mockH - h) / 2;
        currentRoi_ = {x, y, w, h};
        std::fprintf(stderr, "[%s] MOCK software crop: %dx%d at (%d,%d)\n",
                     kName, w, h, x, y);
    } else {
        currentRoi_ = {0, 0, 0, 0};
    }
    std::fprintf(stderr, "[%s] MOCK MODE - synthetic 1920x1080 frames\n", kName);
    return true;
#else
    (void)cfg;
    setLastError(std::string("built without MVS SDK; install Hikrobot MVS and rebuild with -DAOI_WITH_HIKROBOT=ON -DAOI_MVS_ROOT=..."));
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
        setLastError("MV_CC_GetImageBuffer (timeout/no frame)", nRet);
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
    const auto* src = static_cast<const std::uint8_t*>(frame.pBufAddr);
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
            setLastError("MV_CC_ConvertPixelTypeEx (Bayer->BGR)", cvtRet);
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

    const int t = static_cast<int>(mockId % 256);
    for (int y = 0; y < H; ++y) {
        const std::uint8_t gv = static_cast<std::uint8_t>((y * 200) / H);
        for (int x = 0; x < W; ++x) {
            const auto idx = (static_cast<std::size_t>(y) * W + x) * 3u;
            f.data[idx + 0] = static_cast<std::uint8_t>((x * 255) / W);
            f.data[idx + 1] = gv;
            f.data[idx + 2] = static_cast<std::uint8_t>(((x + t) * 255) / (W + 64));
        }
    }
    if (mockId == 1) {
        std::fprintf(stderr, "[%s] MOCK first frame: %dx%d BGR\n", kName, W, H);
    }

    if (currentRoi_.w > 0 && currentRoi_.h > 0) {
        const int x = currentRoi_.x;
        const int y = currentRoi_.y;
        const int w = currentRoi_.w;
        const int h = currentRoi_.h;
        if (x >= 0 && y >= 0 && w > 0 && h > 0 &&
            x + w <= W && y + h <= H) {
            std::vector<std::uint8_t> cropped(static_cast<std::size_t>(w) * h * 3u);
            for (int row = 0; row < h; ++row) {
                const auto srcOff = (static_cast<std::size_t>(y + row) * W + x) * 3u;
                const auto dstOff = static_cast<std::size_t>(row) * w * 3u;
                std::memcpy(cropped.data() + dstOff,
                            f.data.data() + srcOff,
                            static_cast<std::size_t>(w) * 3u);
            }
            f.width  = w;
            f.height = h;
            f.stride = static_cast<std::size_t>(w) * 3u;
            f.data   = std::move(cropped);
        }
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
    currentRoi_ = {0, 0, 0, 0};
#else
    handle_ = nullptr;
    grabbing_ = false;
#endif
}

bool HikCamera::setRoi(int offsetX, int offsetY, int width, int height) {
#ifdef AOI_WITH_HIKROBOT
    if (!handle_ || !grabbing_) {
        setLastError("setRoi: camera not open / not grabbing");
        return false;
    }
    const int stopRet = MV_CC_StopGrabbing(handle_);
    if (stopRet != MV_OK) {
        setLastError("setRoi: MV_CC_StopGrabbing", stopRet);
        logErr("MV_CC_StopGrabbing (pre-ROI)", stopRet);
        return false;
    }
    grabbing_ = false;

    bool ok = true;
    ok = setInt(handle_, "OffsetX", offsetX) && ok;
    ok = setInt(handle_, "OffsetY", offsetY) && ok;
    ok = setInt(handle_, "Width",   width)   && ok;
    ok = setInt(handle_, "Height",  height)  && ok;

    const int startRet = MV_CC_StartGrabbing(handle_);
    if (startRet != MV_OK) {
        setLastError("setRoi: MV_CC_StartGrabbing", startRet);
        logErr("MV_CC_StartGrabbing (post-ROI)", startRet);
        return false;
    }
    grabbing_ = true;

    if (readRoi(handle_, currentRoi_)) {
        std::fprintf(stderr, "[%s] Hardware ROI applied: %dx%d at (%d,%d)\n",
                     kName, currentRoi_.w, currentRoi_.h, currentRoi_.x, currentRoi_.y);
    }
    return ok;
#elif defined(AOI_MOCK_MODE)
    if (width <= 0 || height <= 0) {
        currentRoi_ = {0, 0, 0, 0};
        return true;
    }
    currentRoi_ = {offsetX, offsetY, width, height};
    std::fprintf(stderr, "[%s] MOCK software ROI set: %dx%d at (%d,%d)\n",
                 kName, width, height, offsetX, offsetY);
    return true;
#else
    (void)offsetX; (void)offsetY; (void)width; (void)height;
    return false;
#endif
}

void HikCamera::clearRoi() {
    currentRoi_ = {0, 0, 0, 0};
#ifdef AOI_WITH_HIKROBOT
    if (!handle_) return;
    setInt(handle_, "OffsetX", 0);
    setInt(handle_, "OffsetY", 0);
#endif
}

}