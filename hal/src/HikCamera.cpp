#include "aoi/hal/HikCamera.h"

#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

#ifdef AOI_WITH_HIKROBOT
#include <windows.h>
#include "MvCameraControl.h"
#endif

namespace aoi {

namespace {

constexpr const char* kName = "HikCamera";

#ifdef AOI_WITH_HIKROBOT

// Function-pointer types matching MVS SDK signatures. We declare these here
// (instead of relying on import library linkage) so the resulting binary has
// NO hard dependency on MvCameraControl.dll at load time. The DLL is loaded
// on demand by loadMvsSdk() and resolved via GetProcAddress(). This lets the
// same binary run on a laptop without MVS installed (open() returns false with
// a descriptive error) and on the production PC (DLL present, all calls work).
struct MvsSdk {
    HMODULE module = nullptr;

    using FnInitialize           = int (*)();
    using FnFinalize             = int (*)();
    using FnEnumDevices          = int (*)(unsigned int, void*);
    using FnCreateHandle         = int (*)(void**, const void*);
    using FnDestroyHandle        = int (*)(void*);
    using FnOpenDevice           = int (*)(void*, unsigned int, unsigned short);
    using FnCloseDevice          = int (*)(void*);
    using FnStartGrabbing        = int (*)(void*);
    using FnStopGrabbing         = int (*)(void*);
    using FnGetImageBuffer       = int (*)(void*, void*, int);
    using FnFreeImageBuffer      = int (*)(void*, void*);
    using FnSetEnumValue         = int (*)(void*, const char*, unsigned int);
    using FnSetIntValue          = int (*)(void*, const char*, int);
    using FnSetFloatValue        = int (*)(void*, const char*, float);
    using FnSetBoolValue         = int (*)(void*, const char*, bool);
    using FnGetIntValue          = int (*)(void*, const char*, void*);
    using FnConvertPixelTypeEx   = int (*)(void*, void*);

    FnInitialize          Initialize          = nullptr;
    FnFinalize            Finalize            = nullptr;
    FnEnumDevices         EnumDevices         = nullptr;
    FnCreateHandle        CreateHandle        = nullptr;
    FnDestroyHandle       DestroyHandle       = nullptr;
    FnOpenDevice          OpenDevice          = nullptr;
    FnCloseDevice         CloseDevice         = nullptr;
    FnStartGrabbing       StartGrabbing       = nullptr;
    FnStopGrabbing        StopGrabbing        = nullptr;
    FnGetImageBuffer      GetImageBuffer      = nullptr;
    FnFreeImageBuffer     FreeImageBuffer     = nullptr;
    FnSetEnumValue        SetEnumValue        = nullptr;
    FnSetIntValue         SetIntValue         = nullptr;
    FnSetFloatValue       SetFloatValue       = nullptr;
    FnSetBoolValue        SetBoolValue        = nullptr;
    FnGetIntValue         GetIntValue         = nullptr;
    FnConvertPixelTypeEx  ConvertPixelTypeEx  = nullptr;

    bool loaded() const { return module != nullptr; }

    bool load() {
        if (module) return true;
        // Try multiple paths because MVS SDK installs MvCameraControl.dll to a
        // non-standard location that may not be in PATH. Bare-filename LoadLibrary
        // relies on the standard search order; explicit paths are a safety net.
        const char* kCandidatePaths[] = {
            "MvCameraControl.dll",  // standard search (app dir, system32, PATH)
            "C:\\Program Files (x86)\\Common Files\\MVS\\Runtime\\Win64_x64\\MvCameraControl.dll",
            "C:\\Program Files\\Common Files\\MVS\\Runtime\\Win64_x64\\MvCameraControl.dll",
            nullptr,
        };
        for (int i = 0; kCandidatePaths[i]; ++i) {
            module = ::LoadLibraryA(kCandidatePaths[i]);
            std::fprintf(stderr, "[HikCamera] LoadLibraryA(\"%s\") -> %p\n",
                         kCandidatePaths[i], reinterpret_cast<void*>(module));
            if (module) break;
        }
        if (!module) return false;
        #define RESOLVE(name) name = reinterpret_cast<Fn##name>(::GetProcAddress(module, "MV_CC_" #name))
        RESOLVE(Initialize);
        RESOLVE(Finalize);
        RESOLVE(EnumDevices);
        RESOLVE(CreateHandle);
        RESOLVE(DestroyHandle);
        RESOLVE(OpenDevice);
        RESOLVE(CloseDevice);
        RESOLVE(StartGrabbing);
        RESOLVE(StopGrabbing);
        RESOLVE(GetImageBuffer);
        RESOLVE(FreeImageBuffer);
        RESOLVE(SetEnumValue);
        RESOLVE(SetIntValue);
        RESOLVE(SetFloatValue);
        RESOLVE(SetBoolValue);
        RESOLVE(GetIntValue);
        RESOLVE(ConvertPixelTypeEx);
        #undef RESOLVE
        return Initialize && EnumDevices && CreateHandle && OpenDevice && StartGrabbing;
    }
};

MvsSdk& mvs() {
    static MvsSdk instance;
    return instance;
}

extern "C" void HikCamera_InjectMvsSdkForTesting(const MvsFnTable* table) {
    if (!table) {
        mvs() = MvsSdk{};
        return;
    }
    MvsSdk& sdk = mvs();
    sdk.module = reinterpret_cast<HMODULE>(static_cast<uintptr_t>(1));
    sdk.Initialize          = table->Initialize;
    sdk.Finalize            = table->Finalize;
    sdk.EnumDevices         = table->EnumDevices;
    sdk.CreateHandle        = table->CreateHandle;
    sdk.DestroyHandle       = table->DestroyHandle;
    sdk.OpenDevice          = table->OpenDevice;
    sdk.CloseDevice         = table->CloseDevice;
    sdk.StartGrabbing       = table->StartGrabbing;
    sdk.StopGrabbing        = table->StopGrabbing;
    sdk.GetImageBuffer      = table->GetImageBuffer;
    sdk.FreeImageBuffer     = table->FreeImageBuffer;
    sdk.SetEnumValue        = table->SetEnumValue;
    sdk.SetIntValue         = table->SetIntValue;
    sdk.SetFloatValue       = table->SetFloatValue;
    sdk.SetBoolValue        = table->SetBoolValue;
    sdk.GetIntValue         = table->GetIntValue;
    sdk.ConvertPixelTypeEx  = table->ConvertPixelTypeEx;
}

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
    int ret = mvs().SetEnumValue(handle, key, value);
    if (ret != MV_OK) {
        std::fprintf(stderr, "[%s] setEnum(%s, %u) failed: 0x%x\n", kName, key, value, ret);
        return false;
    }
    return true;
}
bool setFloat(void* handle, const char* key, float value) {
    int ret = mvs().SetFloatValue(handle, key, value);
    if (ret != MV_OK) {
        std::fprintf(stderr, "[%s] setFloat(%s, %g) failed: 0x%x\n", kName, key, value, ret);
        return false;
    }
    return true;
}
bool setBool(void* handle, const char* key, bool value) {
    int ret = mvs().SetBoolValue(handle, key, value);
    if (ret != MV_OK) {
        std::fprintf(stderr, "[%s] setBool(%s, %d) failed: 0x%x\n", kName, key, value ? 1 : 0, ret);
        return false;
    }
    return true;
}
bool setInt(void* handle, const char* key, int value) {
    int ret = mvs().SetIntValue(handle, key, value);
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
    if (!mvs().loaded() && !mvs().load()) {
        setLastError("MvCameraControl.dll not found - install Hikrobot MVS SDK "
                     "or switch source to 'file' for testing without a camera");
        std::fprintf(stderr, "[%s] MvCameraControl.dll not found (PC-proc needs MVS installed)\n", kName);
        return false;
    }

    int nRet = mvs().Initialize();
    if (nRet != MV_OK) {
        setLastError("MV_CC_Initialize", nRet);
        logErr("MV_CC_Initialize", nRet);
        return false;
    }

    unsigned int enumMask = MV_GIGE_DEVICE;
    if (cfg.source == "usb3" || cfg.source == "usb") enumMask = MV_USB_DEVICE;
    else if (cfg.source == "gigE" || cfg.source.empty()) enumMask = MV_GIGE_DEVICE;
    else enumMask = MV_GIGE_DEVICE | MV_USB_DEVICE;

    MV_CC_DEVICE_INFO_LIST deviceList{};
    nRet = mvs().EnumDevices(enumMask, &deviceList);
    if (nRet != MV_OK) {
        setLastError("MV_CC_EnumDevices", nRet);
        logErr("MV_CC_EnumDevices", nRet);
        mvs().Finalize();
        return false;
    }
    if (deviceList.nDeviceNum == 0) {
        const char* maskName = (enumMask == MV_USB_DEVICE) ? "USB"
                              : (enumMask == MV_GIGE_DEVICE) ? "GigE"
                              : "GigE+USB";
        setLastError(std::string("no devices found (searched: ") + maskName + ")");
        std::fprintf(stderr, "[%s] no devices found (mask=0x%x)\n", kName, enumMask);
        mvs().Finalize();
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
            std::string ipsStr;
            for (size_t i = 0; i < ipsFound.size(); ++i) {
                if (i) ipsStr += ", ";
                ipsStr += ipsFound[i];
            }
            setLastError(std::string("no GigE device at IP ") + cfg.ip + " (found: " + ipsStr + ")");
            std::fprintf(stderr, "[%s] no GigE device matched ip=%s\n", kName, cfg.ip.c_str());
            mvs().Finalize();
            return false;
        }
    }

    MV_CC_DEVICE_INFO* pInfo = deviceList.pDeviceInfo[deviceIdx];
    nRet = mvs().CreateHandle(&handle_, pInfo);
    if (nRet != MV_OK) {
        setLastError("MV_CC_CreateHandle", nRet);
        logErr("MV_CC_CreateHandle", nRet);
        mvs().Finalize();
        return false;
    }

    nRet = mvs().OpenDevice(handle_, MV_ACCESS_Exclusive, 0);
    if (nRet != MV_OK) {
        setLastError("MV_CC_OpenDevice (check MVS driver / USB3 vision cable)", nRet);
        logErr("MV_CC_OpenDevice", nRet);
        mvs().DestroyHandle(handle_);
        handle_ = nullptr;
        mvs().Finalize();
        return false;
    }

    setEnum(handle_, "TriggerMode", 0);
    setEnum(handle_, "ExposureAuto", 0);
    setEnum(handle_, "GainAuto", 0);
    setBool(handle_, "AcquisitionFrameRateEnable", cfg.frameRateEnabled);
    if (cfg.frameRateEnabled && cfg.frameRateFps > 0.0f) {
        setFloat(handle_, "AcquisitionFrameRate", cfg.frameRateFps);
    }
    if (cfg.exposureUs > 0) {
        setFloat(handle_, "ExposureTime", static_cast<float>(cfg.exposureUs));
    }
    setFloat(handle_, "Gain", static_cast<float>(cfg.gainDb));
    setInt(handle_, "BlackLevel", cfg.blackLevel);

    nRet = mvs().StartGrabbing(handle_);
    if (nRet != MV_OK) {
        setLastError("MV_CC_StartGrabbing", nRet);
        logErr("MV_CC_StartGrabbing", nRet);
        mvs().CloseDevice(handle_);
        mvs().DestroyHandle(handle_);
        handle_ = nullptr;
        mvs().Finalize();
        return false;
    }

    grabbing_ = true;


    // ALWAYS reset sensor to full frame. Hikrobot cameras persist ROI in
    // non-volatile memory, so the previous session crop survives an
    // app restart. Without this clearRoi(), a 100% cropPct slider value
    // would not restore the original 5472x3648 frame.
    clearRoi();

    // Optional hardware ROI: only when user EXPLICITLY chose cropMode==1 (Hardware)
    // and set cropPct below 100%. If setCenteredRoi fails (sensor rejects the
    // values), log a warning and continue - camera is already grabbing.
    if (cfg.cropMode == 1 && cfg.cropPct > 0 && cfg.cropPct < 100) {
        MVCC_INTVALUE maxW{}, maxH{};
        if (mvs().GetIntValue(handle_, "WidthMax",  &maxW) == MV_OK &&
            mvs().GetIntValue(handle_, "HeightMax", &maxH) == MV_OK) {
            const int w = static_cast<int>(maxW.nCurValue) * cfg.cropPct / 100;
            const int h = static_cast<int>(maxH.nCurValue) * cfg.cropPct / 100;
            if (!setCenteredRoi(w, h)) {
                fprintf(stderr, "[%s] hardware ROI failed (camera continues at full frame): %s\n",
                             kName, lastError_.c_str());
            }
        } else {
            fprintf(stderr, "[%s] could not query sensor max for ROI; skipping\n", kName);
        }
    }



    fprintf(stderr, "[%s] camera started: source=%s ip=%s\n",
                 kName, cfg.source.c_str(), cfg.ip.c_str());
    return true;
#elif defined(AOI_MOCK_MODE)
    (void)cfg;
    grabbing_ = true;
    std::fprintf(stderr, "[%s] MOCK MODE - synthetic 1920x1080 frames\n", kName);
    return true;
#else
    (void)cfg;
    setLastError(std::string("built without MVS SDK; install Hikrobot MVS and rebuild with -DAOI_WITH_HIKROBOT=ON -DAOI_MVS_ROOT=..."));
    std::fprintf(stderr, "[%s] built without AOI_WITH_HIKROBOT; install MVS SDK and rebuild.\n", kName);
    return false;
#endif
}


bool readRoi(void* handle, aoi::HikCamera::RoiRect& out) {
    MVCC_INTVALUE v{};
    if (mvs().GetIntValue(handle, "Width",  &v) != MV_OK) return false;
    out.w = static_cast<int>(v.nCurValue);
    if (mvs().GetIntValue(handle, "Height", &v) != MV_OK) return false;
    out.h = static_cast<int>(v.nCurValue);
    if (mvs().GetIntValue(handle, "OffsetX", &v) != MV_OK) return false;
    out.x = static_cast<int>(v.nCurValue);
    if (mvs().GetIntValue(handle, "OffsetY", &v) != MV_OK) return false;
    out.y = static_cast<int>(v.nCurValue);
    return true;
}

bool HikCamera::setRoi(int offsetX, int offsetY, int width, int height) {
#ifdef AOI_WITH_HIKROBOT
    if (!mvs().loaded()) {
        setLastError("setRoi: MvCameraControl.dll not loaded");
        return false;
    }
    if (!handle_ || !grabbing_) {
        setLastError("setRoi: camera not open / not grabbing");
        return false;
    }
    const int stopRet = mvs().StopGrabbing(handle_);
    if (stopRet != MV_OK) {
        setLastError("setRoi: MV_CC_StopGrabbing", stopRet);
        logErr("MV_CC_StopGrabbing (pre-ROI)", stopRet);
        return false;
    }
    grabbing_ = false;

    // Reset offsets first so Width/Height can grow without being clamped.
    bool ok = true;
    ok = setInt(handle_, "OffsetX", 0) && ok;
    ok = setInt(handle_, "OffsetY", 0) && ok;

    // Read nMin/nMax/nInc so we can safely round the caller values.
    MVCC_INTVALUE wIv{}, hIv{}, oxIv{}, oyIv{};
    int maxW = width, maxH = height, wMin = 0, hMin = 0;
    int wInc = 1, hInc = 1, oxInc = 1, oyInc = 1;
    if (mvs().GetIntValue(handle_, "Width",   &wIv) == MV_OK) {
        maxW = static_cast<int>(wIv.nMax);
        wMin = static_cast<int>(wIv.nMin);
        if (wIv.nInc > 0) wInc = static_cast<int>(wIv.nInc);
    }
    if (mvs().GetIntValue(handle_, "Height",  &hIv) == MV_OK) {
        maxH = static_cast<int>(hIv.nMax);
        hMin = static_cast<int>(hIv.nMin);
        if (hIv.nInc > 0) hInc = static_cast<int>(hIv.nInc);
    }
    if (mvs().GetIntValue(handle_, "OffsetX", &oxIv) == MV_OK && oxIv.nInc > 0) {
        oxInc = static_cast<int>(oxIv.nInc);
    }
    if (mvs().GetIntValue(handle_, "OffsetY", &oyIv) == MV_OK && oyIv.nInc > 0) {
        oyInc = static_cast<int>(oyIv.nInc);
    }

    // Round down to nInc, clamp to [nMin, nMax].
    auto snapDown = [](int v, int inc) { return (v / inc) * inc; };
    auto clampMin = [](int v, int lo) { return v < lo ? lo : v; };
    auto clampMax = [](int v, int hi) { return v > hi ? hi : v; };

    const int w = clampMin(clampMax(snapDown(width,  wInc),  maxW),  wMin);
    const int h = clampMin(clampMax(snapDown(height, hInc),  maxH),  hMin);

    ok = setInt(handle_, "Width",  w) && ok;
    ok = setInt(handle_, "Height", h) && ok;

    // After Width/Height writes, nMax of OffsetX/OffsetY may have shrunk.
    // Re-read so we don't overshoot.
    if (mvs().GetIntValue(handle_, "OffsetX", &oxIv) == MV_OK) maxW = static_cast<int>(oxIv.nMax);
    if (mvs().GetIntValue(handle_, "OffsetY", &oyIv) == MV_OK) maxH = static_cast<int>(oyIv.nMax);

    int x = clampMin(snapDown(offsetX, oxInc), 0);
    int y = clampMin(snapDown(offsetY, oyInc), 0);
    x = clampMax(x, maxW);
    y = clampMax(y, maxH);
    ok = setInt(handle_, "OffsetX", x) && ok;
    ok = setInt(handle_, "OffsetY", y) && ok;

    const int startRet = mvs().StartGrabbing(handle_);
    if (startRet != MV_OK) {
        setLastError("setRoi: MV_CC_StartGrabbing", startRet);
        logErr("MV_CC_StartGrabbing (post-ROI)", startRet);
        return false;
    }
    grabbing_ = true;

    if (readRoi(handle_, currentRoi_)) {
        std::fprintf(stderr, "[%s] setRoi requested=%dx%d@(%d,%d) actual=%dx%d@(%d,%d)\n",
                     kName, width, height, offsetX, offsetY, currentRoi_.w, currentRoi_.h, currentRoi_.x, currentRoi_.y);
    }
    return ok;
#else
    (void)offsetX; (void)offsetY; (void)width; (void)height;
    return false;
#endif
}

bool HikCamera::setCenteredRoi(int width, int height) {
#ifdef AOI_WITH_HIKROBOT
    if (!mvs().loaded()) {
        setLastError("setCenteredRoi: MvCameraControl.dll not loaded");
        return false;
    }
    if (!handle_ || !grabbing_) {
        setLastError("setCenteredRoi: camera not open / not grabbing");
        return false;
    }

    // Any exit path below MUST leave the camera grabbing again: open() only
    // warns when ROI setup fails, so a silent Stop would give the user a camera
    // that opens fine but never delivers a frame.
    auto restartGrabbing = [this]() -> bool {
        const int ret = mvs().StartGrabbing(handle_);
        if (ret != MV_OK) {
            grabbing_ = false;
            setLastError("setCenteredRoi: MV_CC_StartGrabbing", ret);
            logErr("MV_CC_StartGrabbing (post-ROI)", ret);
            return false;
        }
        grabbing_ = true;
        return true;
    };

    const int stopRet = mvs().StopGrabbing(handle_);
    if (stopRet != MV_OK) {
        setLastError("setCenteredRoi: MV_CC_StopGrabbing", stopRet);
        logErr("MV_CC_StopGrabbing (pre-ROI)", stopRet);
        return false;
    }
    grabbing_ = false;

    // Reset offsets first so Width/Height can grow without being clamped.
    bool ok = setInt(handle_, "OffsetX", 0);
    ok = setInt(handle_, "OffsetY", 0) && ok;
    if (!ok) {
        setLastError("setCenteredRoi: failed to reset offsets", 0);
        restartGrabbing();
        return false;
    }

    MVCC_INTVALUE wIv{}, hIv{}, oxIv{}, oyIv{};
    if (mvs().GetIntValue(handle_, "Width",   &wIv) != MV_OK ||
        mvs().GetIntValue(handle_, "Height",  &hIv) != MV_OK ||
        mvs().GetIntValue(handle_, "OffsetX", &oxIv) != MV_OK ||
        mvs().GetIntValue(handle_, "OffsetY", &oyIv) != MV_OK) {
        setLastError("setCenteredRoi: failed to read Width/Height/OffsetX/OffsetY metadata", 0);
        restartGrabbing();
        return false;
    }

    int wMax = static_cast<int>(wIv.nMax);
    int wMin = static_cast<int>(wIv.nMin);
    int wInc = wIv.nInc > 0 ? static_cast<int>(wIv.nInc) : 1;
    int hMax = static_cast<int>(hIv.nMax);
    int hMin = static_cast<int>(hIv.nMin);
    int hInc = hIv.nInc > 0 ? static_cast<int>(hIv.nInc) : 1;
    int oxInc = oxIv.nInc > 0 ? static_cast<int>(oxIv.nInc) : 1;
    int oyInc = oyIv.nInc > 0 ? static_cast<int>(oyIv.nInc) : 1;

    auto snapDown = [](int v, int inc) { return (v / inc) * inc; };
    auto clampMin = [](int v, int lo) { return v < lo ? lo : v; };
    auto clampMax = [](int v, int hi) { return v > hi ? hi : v; };

    int w = clampMin(clampMax(snapDown(width,  wInc),  wMax),  wMin);
    int h = clampMin(clampMax(snapDown(height, hInc),  hMax),  hMin);

    if (!setInt(handle_, "Width",  w) || !setInt(handle_, "Height", h)) {
        setLastError("setCenteredRoi: failed to write Width/Height", 0);
        restartGrabbing();
        return false;
    }

    // Center inside the SENSOR, using WidthMax/HeightMax. On real Hikrobot
    // cameras OffsetX.nMax shrinks to (WidthMax - Width) once Width is written,
    // so the old `(OffsetX.nMax - w) / 2` went negative and clamped to 0 - the
    // crop was pinned to the top-left corner instead of being centered.
    MVCC_INTVALUE wmIv{}, hmIv{};
    int sensorW = wMax;
    int sensorH = hMax;
    if (mvs().GetIntValue(handle_, "WidthMax",  &wmIv) == MV_OK && wmIv.nCurValue > 0) {
        sensorW = static_cast<int>(wmIv.nCurValue);
    }
    if (mvs().GetIntValue(handle_, "HeightMax", &hmIv) == MV_OK && hmIv.nCurValue > 0) {
        sensorH = static_cast<int>(hmIv.nCurValue);
    }
    if (sensorW < w) sensorW = w;
    if (sensorH < h) sensorH = h;

    // Legal offset range is [0, WidthMax - Width]; tighten it with what the
    // sensor itself reports if that is smaller.
    int offMaxX = sensorW - w;
    int offMaxY = sensorH - h;
    if (mvs().GetIntValue(handle_, "OffsetX", &oxIv) == MV_OK && oxIv.nMax > 0 &&
        static_cast<int>(oxIv.nMax) < offMaxX) {
        offMaxX = static_cast<int>(oxIv.nMax);
    }
    if (mvs().GetIntValue(handle_, "OffsetY", &oyIv) == MV_OK && oyIv.nMax > 0 &&
        static_cast<int>(oyIv.nMax) < offMaxY) {
        offMaxY = static_cast<int>(oyIv.nMax);
    }

    const int wantX = (sensorW - w) / 2;
    const int wantY = (sensorH - h) / 2;
    int x = snapDown(clampMax(clampMin(wantX, 0), offMaxX), oxInc);
    int y = snapDown(clampMax(clampMin(wantY, 0), offMaxY), oyInc);

    if (!setInt(handle_, "OffsetX", x) || !setInt(handle_, "OffsetY", y)) {
        setLastError("setCenteredRoi: failed to write OffsetX/OffsetY", 0);
        restartGrabbing();
        return false;
    }

    if (!restartGrabbing()) return false;

    if (readRoi(handle_, currentRoi_)) {
        std::fprintf(stderr,
                     "[%s] setCenteredRoi requested=%dx%d sensor=%dx%d actual=%dx%d@(%d,%d) centerErr=(%d,%d)\n",
                     kName, width, height, sensorW, sensorH,
                     currentRoi_.w, currentRoi_.h, currentRoi_.x, currentRoi_.y,
                     currentRoi_.x - wantX, currentRoi_.y - wantY);
    }
    return true;
#else
    (void)width; (void)height;
    return false;
#endif
}

void HikCamera::clearRoi() {
#ifdef AOI_WITH_HIKROBOT
    currentRoi_ = {0, 0, 0, 0};
    if (!mvs().loaded() || !handle_) {
        grabbing_ = false;
        return;
    }
    if (grabbing_) {
        const int stopRet = mvs().StopGrabbing(handle_);
        if (stopRet != MV_OK) {
            std::fprintf(stderr, "[%s] clearRoi: StopGrabbing failed: 0x%x\n", kName, stopRet);
        }
        grabbing_ = false;
    }

    // Ask the sensor for its true full-frame bounds. The old code hard-coded
    // 5472x3648, so on any other sensor "back to 100%" restored the wrong size
    // (and a failed write in the && chain silently skipped the W/H writes).
    MVCC_INTVALUE wIv{}, hIv{};
    int fullW = 5472;
    int fullH = 3648;
    if (mvs().GetIntValue(handle_, "WidthMax",  &wIv) == MV_OK && wIv.nCurValue > 0) {
        fullW = static_cast<int>(wIv.nCurValue);
    }
    if (mvs().GetIntValue(handle_, "HeightMax", &hIv) == MV_OK && hIv.nCurValue > 0) {
        fullH = static_cast<int>(hIv.nCurValue);
    }

    bool ok = setInt(handle_, "OffsetX", 0);
    ok = setInt(handle_, "OffsetY", 0) && ok;
    ok = setInt(handle_, "Width",    fullW) && ok;
    ok = setInt(handle_, "Height",   fullH) && ok;
    if (!ok) {
        std::fprintf(stderr, "[%s] clearRoi: one or more SetInt failed (sensor ROI may persist)\n", kName);
    }

    const int startRet = mvs().StartGrabbing(handle_);
    if (startRet != MV_OK) {
        logErr("MV_CC_StartGrabbing (clearRoi)", startRet);
        grabbing_ = false;
        return;
    }
    grabbing_ = true;
    if (readRoi(handle_, currentRoi_)) {
        std::fprintf(stderr, "[%s] clearRoi: reset to full frame %dx%d@(%d,%d)\n",
                     kName, currentRoi_.w, currentRoi_.h, currentRoi_.x, currentRoi_.y);
    } else {
        std::fprintf(stderr, "[%s] clearRoi: reset to full frame %dx%d (read-back failed)\n",
                     kName, fullW, fullH);
    }
#elif defined(AOI_MOCK_MODE)
    grabbing_ = false;
    currentRoi_ = {0, 0, 0, 0};
#else
    handle_ = nullptr;
#endif
}
bool HikCamera::grab(Frame& out, int timeoutMs) {
#ifdef AOI_WITH_HIKROBOT
    if (!mvs().loaded()) {
        if (!mvs().load()) {
            setLastError("MvCameraControl.dll not found");
            return false;
        }
    }
    if (!handle_ || !grabbing_) return false;

    MV_FRAME_OUT frame{};
    int nRet = mvs().GetImageBuffer(handle_, &frame, timeoutMs);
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

        const int cvtRet = mvs().ConvertPixelTypeEx(handle_, &cvt);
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
        const int freeRet = mvs().FreeImageBuffer(handle_, &frame);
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
    if (!mvs().loaded()) {
        handle_ = nullptr;
        grabbing_ = false;
        return;
    }
    if (handle_) {
        if (grabbing_) {
            const int r = mvs().StopGrabbing(handle_);
            if (r != MV_OK) logErr("MV_CC_StopGrabbing", r);
            grabbing_ = false;
        }
        const int r1 = mvs().CloseDevice(handle_);
        if (r1 != MV_OK) logErr("MV_CC_CloseDevice", r1);
        const int r2 = mvs().DestroyHandle(handle_);
        if (r2 != MV_OK) logErr("MV_CC_DestroyHandle", r2);
        handle_ = nullptr;
    }
    const int r3 = mvs().Finalize();
    if (r3 != MV_OK) logErr("MV_CC_Finalize", r3);
#elif defined(AOI_MOCK_MODE)
    grabbing_ = false;
#else
    handle_ = nullptr;
    grabbing_ = false;
#endif
}

} // namespace aoi
