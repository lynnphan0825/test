#include "aoi/hal/HikCamera.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

#ifdef AOI_WITH_HIKROBOT
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "MvCameraControl.h"
#endif

namespace aoi {

    namespace {

        constexpr const char* kName = "HikCamera";

        std::string toLowerTrimmed(std::string s) {
            auto notSpace = [](unsigned char ch) { return !std::isspace(ch); };
            s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
            s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
            std::transform(s.begin(), s.end(), s.begin(),
                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        }

#ifdef AOI_WITH_HIKROBOT

        std::atomic<int> g_mvsInitRefs{ 0 };

        struct MvsSdk {
            HMODULE module = nullptr;
            bool injected = false;

            using FnInitialize = int (*)();
            using FnFinalize = int (*)();
            using FnEnumDevices = int (*)(unsigned int, void*);
            using FnCreateHandle = int (*)(void**, const void*);
            using FnDestroyHandle = int (*)(void*);
            using FnOpenDevice = int (*)(void*, unsigned int, unsigned short);
            using FnCloseDevice = int (*)(void*);
            using FnStartGrabbing = int (*)(void*);
            using FnStopGrabbing = int (*)(void*);
            using FnGetImageBuffer = int (*)(void*, void*, int);
            using FnFreeImageBuffer = int (*)(void*, void*);
            using FnSetEnumValue = int (*)(void*, const char*, unsigned int);
            using FnSetIntValue = int (*)(void*, const char*, int);
            using FnSetFloatValue = int (*)(void*, const char*, float);
            using FnSetBoolValue = int (*)(void*, const char*, bool);
            using FnGetIntValue = int (*)(void*, const char*, void*);
            using FnConvertPixelTypeEx = int (*)(void*, void*);
            using FnGetOptimalPacketSize = int (*)(void*);
            using FnSetImageNodeNum = int (*)(void*, unsigned int);

            FnInitialize           Initialize = nullptr;
            FnFinalize             Finalize = nullptr;
            FnEnumDevices          EnumDevices = nullptr;
            FnCreateHandle         CreateHandle = nullptr;
            FnDestroyHandle        DestroyHandle = nullptr;
            FnOpenDevice           OpenDevice = nullptr;
            FnCloseDevice          CloseDevice = nullptr;
            FnStartGrabbing        StartGrabbing = nullptr;
            FnStopGrabbing         StopGrabbing = nullptr;
            FnGetImageBuffer       GetImageBuffer = nullptr;
            FnFreeImageBuffer      FreeImageBuffer = nullptr;
            FnSetEnumValue         SetEnumValue = nullptr;
            FnSetIntValue          SetIntValue = nullptr;
            FnSetFloatValue        SetFloatValue = nullptr;
            FnSetBoolValue         SetBoolValue = nullptr;
            FnGetIntValue          GetIntValue = nullptr;
            FnConvertPixelTypeEx   ConvertPixelTypeEx = nullptr;
            FnGetOptimalPacketSize GetOptimalPacketSize = nullptr;
            FnSetImageNodeNum      SetImageNodeNum = nullptr;

            bool loaded() const { return module != nullptr; }

            bool load() {
                if (module) return true;
                const char* kCandidatePaths[] = {
                    "MvCameraControl.dll",
                    "C:\\Program Files (x86)\\Common Files\\MVS\\Runtime\\Win64_x64\\MvCameraControl.dll",
                    "C:\\Program Files\\Common Files\\MVS\\Runtime\\Win64_x64\\MvCameraControl.dll",
                    nullptr,
                };
                for (int i = 0; kCandidatePaths[i]; ++i) {
                    const char* p = kCandidatePaths[i];
                    const bool hasDir = (std::strchr(p, '\\') != nullptr || std::strchr(p, '/') != nullptr);
                    module = hasDir
                        ? ::LoadLibraryExA(p, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH)
                        : ::LoadLibraryA(p);
                    std::fprintf(stderr, "[HikCamera] LoadLibrary(\"%s\") -> %p\n",
                        p, reinterpret_cast<void*>(module));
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
                RESOLVE(GetOptimalPacketSize);
                RESOLVE(SetImageNodeNum);
#undef RESOLVE

                const bool coreOk = Initialize && Finalize && EnumDevices && CreateHandle &&
                    DestroyHandle && OpenDevice && CloseDevice &&
                    StartGrabbing && StopGrabbing &&
                    GetImageBuffer && FreeImageBuffer &&
                    SetEnumValue && SetIntValue && SetFloatValue &&
                    SetBoolValue && GetIntValue;
                if (!coreOk) {
                    ::FreeLibrary(module);
                    *this = MvsSdk{};
                    return false;
                }
                return true;
            }
        };

        MvsSdk& mvs() {
            static MvsSdk instance;
            return instance;
        }

        bool acquireSdkInit() {
            if (mvs().injected) {
                return mvs().Initialize ? (mvs().Initialize() == MV_OK) : false;
            }
            if (g_mvsInitRefs.fetch_add(1) == 0) {
                const int ret = mvs().Initialize ? mvs().Initialize() : -1;
                if (ret != MV_OK) {
                    g_mvsInitRefs.fetch_sub(1);
                    return false;
                }
            }
            return true;
        }

        int acquireSdkInitWithRet() {
            if (mvs().injected) {
                return mvs().Initialize ? mvs().Initialize() : -1;
            }
            if (g_mvsInitRefs.fetch_add(1) == 0) {
                const int ret = mvs().Initialize ? mvs().Initialize() : -1;
                if (ret != MV_OK) {
                    g_mvsInitRefs.fetch_sub(1);
                    return ret;
                }
            }
            return MV_OK;
        }

        void releaseSdkInit() {
            if (mvs().injected) {
                if (mvs().Finalize) mvs().Finalize();
                return;
            }
            if (g_mvsInitRefs.fetch_sub(1) == 1) {
                if (mvs().Finalize) {
                    const int r = mvs().Finalize();
                    if (r != MV_OK) {
                        std::fprintf(stderr, "[%s] MV_CC_Finalize failed: 0x%x\n", kName, r);
                    }
                }
            }
        }

        bool isBayer8(unsigned int mvPixelType) {
            return mvPixelType == PixelType_Gvsp_BayerRG8 ||
                mvPixelType == PixelType_Gvsp_BayerBG8 ||
                mvPixelType == PixelType_Gvsp_BayerGB8 ||
                mvPixelType == PixelType_Gvsp_BayerGR8;
        }

        bool gigeIpMatches(const MV_GIGE_DEVICE_INFO& gige, const std::string& wantIpRaw) {
            const std::string wantIp = toLowerTrimmed(wantIpRaw);
            if (wantIp.empty()) return true;
            char be[32] = {};
            char le[32] = {};
            std::snprintf(be, sizeof(be), "%u.%u.%u.%u",
                (gige.nCurrentIp >> 24) & 0xFF,
                (gige.nCurrentIp >> 16) & 0xFF,
                (gige.nCurrentIp >> 8) & 0xFF,
                (gige.nCurrentIp) & 0xFF);
            std::snprintf(le, sizeof(le), "%u.%u.%u.%u",
                (gige.nCurrentIp) & 0xFF,
                (gige.nCurrentIp >> 8) & 0xFF,
                (gige.nCurrentIp >> 16) & 0xFF,
                (gige.nCurrentIp >> 24) & 0xFF);
            return wantIp == be || wantIp == le;
        }

        void logGigEDevice(const MV_CC_DEVICE_INFO* info, int index) {
            if (!info || info->nTLayerType != MV_GIGE_DEVICE) return;
            const auto& gige = info->SpecialInfo.stGigEInfo;
            char big[32] = {};
            std::snprintf(big, sizeof(big), "%u.%u.%u.%u",
                (gige.nCurrentIp >> 24) & 0xFF,
                (gige.nCurrentIp >> 16) & 0xFF,
                (gige.nCurrentIp >> 8) & 0xFF,
                (gige.nCurrentIp) & 0xFF);
            std::fprintf(stderr,
                "[%s] device[%d] raw=0x%08x ip=%s name='%s' serial='%s'\n",
                kName, index,
                static_cast<unsigned>(gige.nCurrentIp),
                big,
                gige.chUserDefinedName,
                gige.chSerialNumber);
        }

        bool setEnum(void* handle, const char* key, unsigned int value, bool quiet = false) {
            if (!mvs().SetEnumValue) return false;
            int ret = mvs().SetEnumValue(handle, key, value);
            if (ret != MV_OK) {
                if (!quiet) std::fprintf(stderr, "[%s] setEnum(%s, %u) failed: 0x%x\n", kName, key, value, ret);
                return false;
            }
            return true;
        }

        bool setFloat(void* handle, const char* key, float value) {
            if (!mvs().SetFloatValue) return false;
            int ret = mvs().SetFloatValue(handle, key, value);
            if (ret != MV_OK) {
                std::fprintf(stderr, "[%s] setFloat(%s, %g) failed: 0x%x\n", kName, key, value, ret);
                return false;
            }
            return true;
        }

        bool setBool(void* handle, const char* key, bool value) {
            if (!mvs().SetBoolValue) return false;
            int ret = mvs().SetBoolValue(handle, key, value);
            if (ret != MV_OK) {
                std::fprintf(stderr, "[%s] setBool(%s, %d) failed: 0x%x\n", kName, key, value ? 1 : 0, ret);
                return false;
            }
            return true;
        }

        bool setInt(void* handle, const char* key, int value) {
            if (!mvs().SetIntValue) return false;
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

        struct IntConstraint {
            int min = 0;
            int max = 0;
            int inc = 1;

            int apply(int val) const {
                const int snapped = (inc > 0) ? ((val / inc) * inc) : val;
                if (snapped < min) return min;
                if (snapped > max) return max;
                return snapped;
            }
        };

        IntConstraint queryConstraint(void* handle, const char* key, int fallBackMax, bool* queryOk = nullptr) {
            IntConstraint c{ 0, fallBackMax, 1 };
            MVCC_INTVALUE iv{};

            if (mvs().GetIntValue && mvs().GetIntValue(handle, key, &iv) == MV_OK) {
                c.min = static_cast<int>(iv.nMin);
                c.max = static_cast<int>(iv.nMax);
                if (iv.nInc > 0) c.inc = static_cast<int>(iv.nInc);
                if (queryOk) *queryOk = true;
            }
            else if (queryOk) {
                *queryOk = false;
            }
            return c;
        }

        bool readRoi(void* handle, aoi::HikCamera::RoiRect& out) {
            if (!mvs().GetIntValue) return false;
            MVCC_INTVALUE v{};
            if (mvs().GetIntValue(handle, "Width", &v) != MV_OK) return false;
            out.w = static_cast<int>(v.nCurValue);
            if (mvs().GetIntValue(handle, "Height", &v) != MV_OK) return false;
            out.h = static_cast<int>(v.nCurValue);
            if (mvs().GetIntValue(handle, "OffsetX", &v) != MV_OK) return false;
            out.x = static_cast<int>(v.nCurValue);
            if (mvs().GetIntValue(handle, "OffsetY", &v) != MV_OK) return false;
            out.y = static_cast<int>(v.nCurValue);
            return true;
        }

#endif // AOI_WITH_HIKROBOT

    } // namespace

    HikCamera::HikCamera() = default;

    HikCamera::~HikCamera() { close(); }

    void HikCamera::setLastError(const char* what, int ret) {
        char buf[192];
        std::snprintf(buf, sizeof(buf), "[HikCamera] %s failed: 0x%x", what, ret);
        std::lock_guard<std::mutex> lock(errMutex_);
        lastError_ = buf;
    }

    void HikCamera::setLastError(const std::string& msg) {
        std::lock_guard<std::mutex> lock(errMutex_);
        lastError_ = msg;
    }

    std::string HikCamera::lastError() const {
        std::lock_guard<std::mutex> lock(errMutex_);
        return lastError_;
    }

    HikCamera::RoiRect HikCamera::currentRoi() const {
        std::lock_guard<std::mutex> lock(errMutex_);
        return currentRoi_;
    }

    bool HikCamera::open(const CameraConfig& cfg) {
        std::lock_guard<std::mutex> lock(opMutex_);
        closeLocked();
        setLastError(std::string());
        loggedFirstFrame_ = false;

#ifdef AOI_WITH_HIKROBOT
        if (!mvs().loaded() && !mvs().load()) {
            setLastError("MvCameraControl.dll not found - install Hikrobot MVS SDK "
                "or switch source to 'file' for testing without a camera");
            std::fprintf(stderr, "[%s] MvCameraControl.dll not found\n", kName);
            return false;
        }

        int nRet = acquireSdkInitWithRet();
        if (nRet != MV_OK) {
            setLastError("MV_CC_Initialize", nRet);
            logErr("MV_CC_Initialize", nRet);
            return false;
        }
        sdkInitialized_ = true;

        const std::string srcLower = toLowerTrimmed(cfg.source);
        unsigned int enumMask = MV_GIGE_DEVICE;
        if (srcLower == "usb3" || srcLower == "usb") enumMask = MV_USB_DEVICE;
        else if (srcLower == "gige" || srcLower.empty()) enumMask = MV_GIGE_DEVICE;
        else enumMask = MV_GIGE_DEVICE | MV_USB_DEVICE;

        MV_CC_DEVICE_INFO_LIST deviceList{};
        nRet = mvs().EnumDevices(enumMask, &deviceList);
        if (nRet != MV_OK) {
            setLastError("MV_CC_EnumDevices", nRet);
            logErr("MV_CC_EnumDevices", nRet);
            closeLocked();
            return false;
        }
        if (deviceList.nDeviceNum == 0) {
            const char* maskName = (enumMask == MV_USB_DEVICE) ? "USB"
                : (enumMask == MV_GIGE_DEVICE) ? "GigE"
                : "GigE+USB";
            setLastError(std::string("no devices found (searched: ") + maskName + ")");
            std::fprintf(stderr, "[%s] no devices found (mask=0x%x)\n", kName, enumMask);
            closeLocked();
            return false;
        }

        int deviceIdx = 0;
        const std::string wantIp = toLowerTrimmed(cfg.ip);
        if ((enumMask & MV_GIGE_DEVICE) && !wantIp.empty()) {
            std::fprintf(stderr, "[%s] looking for GigE device ip=%s (%u enumerated)\n",
                kName, wantIp.c_str(), deviceList.nDeviceNum);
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
                    (gige.nCurrentIp >> 8) & 0xFF,
                    (gige.nCurrentIp) & 0xFF);
                ipsFound.push_back(ipstr);
                if (gigeIpMatches(gige, wantIp)) {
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
                setLastError(std::string("no GigE device at IP ") + wantIp + " (found: " + ipsStr + ")");
                std::fprintf(stderr, "[%s] no GigE device matched ip=%s\n", kName, wantIp.c_str());
                closeLocked();
                return false;
            }
        }

        MV_CC_DEVICE_INFO* pInfo = deviceList.pDeviceInfo[deviceIdx];
        nRet = mvs().CreateHandle(&handle_, pInfo);
        if (nRet != MV_OK || !handle_) {
            setLastError("MV_CC_CreateHandle", nRet);
            logErr("MV_CC_CreateHandle", nRet);
            handle_ = nullptr;
            closeLocked();
            return false;
        }

        nRet = mvs().OpenDevice(handle_, MV_ACCESS_Exclusive, 0);
        if (nRet != MV_OK) {
            setLastError("MV_CC_OpenDevice (check driver / cable / another MVS client)", nRet);
            logErr("MV_CC_OpenDevice", nRet);
            closeLocked();
            return false;
        }

        // GigE optimal packet size (or explicit override) + internal SDK buffer nodes.
        if (pInfo && pInfo->nTLayerType == MV_GIGE_DEVICE) {
            if (cfg.gigePacketSize > 0) {
                setInt(handle_, "GevSCPSPacketSize", cfg.gigePacketSize);
            }
            else if (mvs().GetOptimalPacketSize) {
                const int pktSize = mvs().GetOptimalPacketSize(handle_);
                if (pktSize > 0) {
                    setInt(handle_, "GevSCPSPacketSize", pktSize);
                    std::fprintf(stderr, "[%s] GigE optimal packet size=%d\n", kName, pktSize);
                }
                else {
                    std::fprintf(stderr, "[%s] GetOptimalPacketSize warning: 0x%x\n", kName, pktSize);
                }
            }
        }
        if (mvs().SetImageNodeNum && cfg.grabImageNodeNum > 0) {
            const unsigned int nodes = static_cast<unsigned int>(std::min(30, std::max(1, cfg.grabImageNodeNum)));
            const int nodeRet = mvs().SetImageNodeNum(handle_, nodes);
            if (nodeRet != MV_OK) {
                std::fprintf(stderr, "[%s] SetImageNodeNum(%u) warning: 0x%x\n", kName, nodes, nodeRet);
            }
        }

        // Configure acquisition, exposure, gain, white balance BEFORE StartGrabbing.
        setEnum(handle_, "AcquisitionMode", MV_ACQ_MODE_CONTINUOUS);
        setEnum(handle_, "TriggerMode", 0);
        setEnum(handle_, "ExposureAuto", 0);
        setEnum(handle_, "GainAuto", 0);
        setEnum(handle_, "BalanceWhiteAuto",
            cfg.autoWhiteBalanceOnce ? MV_BALANCEWHITE_AUTO_ONCE : MV_BALANCEWHITE_AUTO_OFF,
            /*quiet=*/true); // mono cameras do not expose BalanceWhiteAuto

        setBool(handle_, "AcquisitionFrameRateEnable", cfg.frameRateEnabled);
        if (cfg.frameRateEnabled && cfg.frameRateFps > 0.0) {
            setFloat(handle_, "AcquisitionFrameRate", static_cast<float>(cfg.frameRateFps));
        }
        if (cfg.exposureUs > 0) {
            setFloat(handle_, "ExposureTime", static_cast<float>(cfg.exposureUs));
        }
        setFloat(handle_, "Gain", static_cast<float>(cfg.gainDb));
        setInt(handle_, "BlackLevel", cfg.blackLevel);

        // Always reset sensor ROI to full frame before starting stream so stale
        // non-volatile ROI from a previous session never persists unintentionally.
        clearRoiStoppedLocked();

        if (cfg.cropMode == 1 && cfg.cropPct > 0 && cfg.cropPct < 100) {
            MVCC_INTVALUE maxW{}, maxH{};
            if (mvs().GetIntValue &&
                mvs().GetIntValue(handle_, "WidthMax", &maxW) == MV_OK &&
                mvs().GetIntValue(handle_, "HeightMax", &maxH) == MV_OK) {
                const int w = static_cast<int>(static_cast<long long>(maxW.nCurValue) * cfg.cropPct / 100);
                const int h = static_cast<int>(static_cast<long long>(maxH.nCurValue) * cfg.cropPct / 100);
                if (!applyCenteredRoiStoppedLocked(w, h)) {
                    std::fprintf(stderr, "[%s] hardware ROI failed (continuing at full frame): %s\n",
                        kName, lastError().c_str());
                }
            }
        }
        else if (cfg.width > 0 && cfg.height > 0) {
            if (!applyCenteredRoiStoppedLocked(cfg.width, cfg.height)) {
                std::fprintf(stderr, "[%s] custom resolution ROI failed (continuing at full frame): %s\n",
                    kName, lastError().c_str());
            }
        }

        nRet = mvs().StartGrabbing(handle_);
        if (nRet != MV_OK) {
            setLastError("MV_CC_StartGrabbing", nRet);
            logErr("MV_CC_StartGrabbing", nRet);
            closeLocked();
            return false;
        }
        grabbing_ = true;

        {
            std::lock_guard<std::mutex> errLock(errMutex_);
            readRoi(handle_, currentRoi_);
        }

        std::fprintf(stderr, "[%s] camera started: source=%s ip=%s roi=%dx%d@(%d,%d)\n",
            kName, cfg.source.c_str(), wantIp.c_str(),
            currentRoi_.w, currentRoi_.h, currentRoi_.x, currentRoi_.y);
        return true;

#elif defined(AOI_MOCK_MODE)
        (void)cfg;
        grabbing_ = true;
        std::fprintf(stderr, "[%s] MOCK MODE - synthetic 1920x1080 frames\n", kName);
        return true;
#else
        (void)cfg;
        setLastError("built without MVS SDK; install Hikrobot MVS and rebuild with -DAOI_WITH_HIKROBOT=ON");
        std::fprintf(stderr, "[%s] built without AOI_WITH_HIKROBOT; install MVS SDK and rebuild.\n", kName);
        return false;
#endif
    }

#ifdef AOI_WITH_HIKROBOT
    bool HikCamera::clearRoiStoppedLocked() {
        {
            std::lock_guard<std::mutex> errLock(errMutex_);
            currentRoi_ = { 0, 0, 0, 0 };
        }
        if (!mvs().loaded() || !handle_) return false;

        MVCC_INTVALUE wIv{}, hIv{};
        int fullW = 5472;
        int fullH = 3648;
        if (mvs().GetIntValue && mvs().GetIntValue(handle_, "WidthMax", &wIv) == MV_OK && wIv.nCurValue > 0) {
            fullW = static_cast<int>(wIv.nCurValue);
        }
        if (mvs().GetIntValue && mvs().GetIntValue(handle_, "HeightMax", &hIv) == MV_OK && hIv.nCurValue > 0) {
            fullH = static_cast<int>(hIv.nCurValue);
        }

        bool ok = setInt(handle_, "OffsetX", 0);
        ok = setInt(handle_, "OffsetY", 0) && ok;
        ok = setInt(handle_, "Width", fullW) && ok;
        ok = setInt(handle_, "Height", fullH) && ok;

        RoiRect r{ 0, 0, fullW, fullH };
        readRoi(handle_, r);
        {
            std::lock_guard<std::mutex> errLock(errMutex_);
            currentRoi_ = r;
        }
        return ok;
    }

    bool HikCamera::applyCenteredRoiStoppedLocked(int width, int height) {
        if (!mvs().loaded() || !handle_) return false;

        bool ok = setInt(handle_, "OffsetX", 0);
        ok = setInt(handle_, "OffsetY", 0) && ok;
        if (!ok) {
            setLastError("setCenteredRoi: failed to reset offsets", 0);
            return false;
        }

        bool okW = false, okH = false, okOx = false, okOy = false;
        const IntConstraint wC = queryConstraint(handle_, "Width", width, &okW);
        const IntConstraint hC = queryConstraint(handle_, "Height", height, &okH);
        const IntConstraint oxC = queryConstraint(handle_, "OffsetX", 0, &okOx);
        const IntConstraint oyC = queryConstraint(handle_, "OffsetY", 0, &okOy);

        if (!okW || !okH || !okOx || !okOy) {
            setLastError("setCenteredRoi: failed to read Width/Height/OffsetX/OffsetY metadata", 0);
            return false;
        }

        const int w = wC.apply(width);
        const int h = hC.apply(height);
        if (!setInt(handle_, "Width", w) || !setInt(handle_, "Height", h)) {
            setLastError("setCenteredRoi: failed to write Width/Height", 0);
            return false;
        }

        int sensorW = wC.max;
        int sensorH = hC.max;
        MVCC_INTVALUE wmIv{}, hmIv{};
        if (mvs().GetIntValue && mvs().GetIntValue(handle_, "WidthMax", &wmIv) == MV_OK && wmIv.nCurValue > 0) {
            sensorW = static_cast<int>(wmIv.nCurValue);
        }
        if (mvs().GetIntValue && mvs().GetIntValue(handle_, "HeightMax", &hmIv) == MV_OK && hmIv.nCurValue > 0) {
            sensorH = static_cast<int>(hmIv.nCurValue);
        }
        if (sensorW < w) sensorW = w;
        if (sensorH < h) sensorH = h;

        IntConstraint finalOx{ 0, sensorW - w, oxC.inc };
        IntConstraint finalOy{ 0, sensorH - h, oyC.inc };
        const IntConstraint postOx = queryConstraint(handle_, "OffsetX", finalOx.max);
        const IntConstraint postOy = queryConstraint(handle_, "OffsetY", finalOy.max);
        if (postOx.max > 0 && postOx.max < finalOx.max) finalOx.max = postOx.max;
        if (postOy.max > 0 && postOy.max < finalOy.max) finalOy.max = postOy.max;

        const int wantX = (sensorW - w) / 2;
        const int wantY = (sensorH - h) / 2;
        const int x = finalOx.apply(wantX);
        const int y = finalOy.apply(wantY);

        if (!setInt(handle_, "OffsetX", x) || !setInt(handle_, "OffsetY", y)) {
            setLastError("setCenteredRoi: failed to write OffsetX/OffsetY", 0);
            return false;
        }

        RoiRect r{ x, y, w, h };
        readRoi(handle_, r);
        {
            std::lock_guard<std::mutex> errLock(errMutex_);
            currentRoi_ = r;
        }
        return true;
    }
#endif

    bool HikCamera::setRoi(int offsetX, int offsetY, int width, int height) {
#ifdef AOI_WITH_HIKROBOT
        std::lock_guard<std::mutex> lock(opMutex_);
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
        loggedFirstFrame_ = false;

        bool ok = setInt(handle_, "OffsetX", 0);
        ok = setInt(handle_, "OffsetY", 0) && ok;

        const int w = queryConstraint(handle_, "Width", width).apply(width);
        const int h = queryConstraint(handle_, "Height", height).apply(height);
        ok = setInt(handle_, "Width", w) && ok;
        ok = setInt(handle_, "Height", h) && ok;

        const int x = queryConstraint(handle_, "OffsetX", 0).apply(offsetX);
        const int y = queryConstraint(handle_, "OffsetY", 0).apply(offsetY);
        ok = setInt(handle_, "OffsetX", x) && ok;
        ok = setInt(handle_, "OffsetY", y) && ok;

        const int startRet = mvs().StartGrabbing(handle_);
        if (startRet != MV_OK) {
            setLastError("setRoi: MV_CC_StartGrabbing", startRet);
            logErr("MV_CC_StartGrabbing (post-ROI)", startRet);
            return false;
        }
        grabbing_ = true;

        RoiRect r{};
        if (readRoi(handle_, r)) {
            {
                std::lock_guard<std::mutex> errLock(errMutex_);
                currentRoi_ = r;
            }
            std::fprintf(stderr, "[%s] setRoi requested=%dx%d@(%d,%d) actual=%dx%d@(%d,%d)\n",
                kName, width, height, offsetX, offsetY, r.w, r.h, r.x, r.y);
        }
        return ok;
#else
        (void)offsetX; (void)offsetY; (void)width; (void)height;
        return false;
#endif
    }

    bool HikCamera::setCenteredRoi(int width, int height) {
#ifdef AOI_WITH_HIKROBOT
        std::lock_guard<std::mutex> lock(opMutex_);
        if (!mvs().loaded()) {
            setLastError("setCenteredRoi: MvCameraControl.dll not loaded");
            return false;
        }
        if (!handle_ || !grabbing_) {
            setLastError("setCenteredRoi: camera not open / not grabbing");
            return false;
        }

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
        loggedFirstFrame_ = false;

        const bool ok = applyCenteredRoiStoppedLocked(width, height);
        if (!restartGrabbing()) return false;
        return ok;
#else
        (void)width; (void)height;
        return false;
#endif
    }

    void HikCamera::clearRoi() {
#ifdef AOI_WITH_HIKROBOT
        std::lock_guard<std::mutex> lock(opMutex_);
        if (!mvs().loaded() || !handle_) {
            grabbing_ = false;
            std::lock_guard<std::mutex> errLock(errMutex_);
            currentRoi_ = { 0, 0, 0, 0 };
            return;
        }
        if (grabbing_) {
            const int stopRet = mvs().StopGrabbing(handle_);
            if (stopRet != MV_OK) {
                std::fprintf(stderr, "[%s] clearRoi: StopGrabbing failed: 0x%x\n", kName, stopRet);
            }
            grabbing_ = false;
        }
        loggedFirstFrame_ = false;

        clearRoiStoppedLocked();

        const int startRet = mvs().StartGrabbing(handle_);
        if (startRet != MV_OK) {
            logErr("MV_CC_StartGrabbing (clearRoi)", startRet);
            grabbing_ = false;
            return;
        }
        grabbing_ = true;
#elif defined(AOI_MOCK_MODE)
        std::lock_guard<std::mutex> lock(opMutex_);
        grabbing_ = false;
        std::lock_guard<std::mutex> errLock(errMutex_);
        currentRoi_ = { 0, 0, 0, 0 };
#else
        std::lock_guard<std::mutex> lock(opMutex_);
        handle_ = nullptr;
        grabbing_ = false;
#endif
    }

    bool HikCamera::grab(Frame& out, int timeoutMs) {
#ifdef AOI_WITH_HIKROBOT
        std::lock_guard<std::mutex> lock(opMutex_);
        if (!mvs().loaded() || !mvs().GetImageBuffer || !mvs().FreeImageBuffer) {
            setLastError("MvCameraControl.dll not loaded");
            return false;
        }
        if (!handle_ || !grabbing_) return false;

        MV_FRAME_OUT frame{};
        const int nRet = mvs().GetImageBuffer(handle_, &frame, timeoutMs);
        if (nRet != MV_OK) {
            setLastError("MV_CC_GetImageBuffer (timeout/no frame)", nRet);
            return false;
        }

        auto releaseBuffer = [&]() {
            const int freeRet = mvs().FreeImageBuffer(handle_, &frame);
            if (freeRet != MV_OK) logErr("MV_CC_FreeImageBuffer", freeRet);
            };

        const int w = static_cast<int>(frame.stFrameInfo.nWidth);
        const int h = static_cast<int>(frame.stFrameInfo.nHeight);
        const auto bytes = static_cast<std::size_t>(frame.stFrameInfo.nFrameLen);
        const auto* src = static_cast<const std::uint8_t*>(frame.pBufAddr);

        if (!src || w <= 0 || h <= 0 || bytes == 0) {
            releaseBuffer();
            setLastError("grab: empty/invalid buffer returned by SDK");
            return false;
        }

        if (frame.stFrameInfo.nLostPacket > 0) {
            const unsigned int lost = frame.stFrameInfo.nLostPacket;
            releaseBuffer();
            char msg[128];
            std::snprintf(msg, sizeof(msg),
                "grab: frame dropped due to %u lost GigE packet(s)", lost);
            setLastError(msg);
            std::fprintf(stderr, "[%s] %s\n", kName, msg);
            return false;
        }

        const unsigned int px = frame.stFrameInfo.enPixelType;
        if (!loggedFirstFrame_) {
            std::fprintf(stderr, "[%s] first frame: %dx%d pixelType=0x%x bytes=%zu\n",
                kName, w, h, px, bytes);
            loggedFirstFrame_ = true;
        }

        Frame f;
        f.width = w;
        f.height = h;
        f.frameId = frame.stFrameInfo.nFrameNum;

        bool ok = false;
        if (px == PixelType_Gvsp_Mono8) {
            const std::size_t needed = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
            if (bytes >= needed) {
                f.format = PixelFormat::Mono8;
                f.channels = 1;
                f.stride = static_cast<std::size_t>(w);
                f.data.assign(src, src + needed);
                ok = true;
            }
            else {
                setLastError("grab: truncated Mono8 frame");
            }
        }
        else if (px == PixelType_Gvsp_BGR8_Packed) {
            const std::size_t needed = static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 3u;
            if (bytes >= needed) {
                f.format = PixelFormat::Bgr8;
                f.channels = 3;
                f.stride = static_cast<std::size_t>(w) * 3u;
                f.data.assign(src, src + needed);
                ok = true;
            }
            else {
                setLastError("grab: truncated BGR8 frame");
            }
        }
        else if (mvs().ConvertPixelTypeEx) {
            const std::size_t dstSize = static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 3u;
            f.data.resize(dstSize);

            MV_CC_PIXEL_CONVERT_PARAM_EX cvt{};
            cvt.nWidth = static_cast<unsigned int>(w);
            cvt.nHeight = static_cast<unsigned int>(h);
            cvt.enSrcPixelType = static_cast<MvGvspPixelType>(px);
            cvt.pSrcData = static_cast<unsigned char*>(frame.pBufAddr);
            cvt.nSrcDataLen = static_cast<unsigned int>(bytes);
            cvt.enDstPixelType = PixelType_Gvsp_BGR8_Packed;
            cvt.pDstBuffer = f.data.data();
            cvt.nDstLen = static_cast<unsigned int>(dstSize);
            cvt.nDstBufferSize = static_cast<unsigned int>(dstSize);

            const int cvtRet = mvs().ConvertPixelTypeEx(handle_, &cvt);
            if (cvtRet == MV_OK) {
                f.format = PixelFormat::Bgr8;
                f.channels = 3;
                f.stride = static_cast<std::size_t>(w) * 3u;
                ok = true;
            }
            else {
                setLastError("MV_CC_ConvertPixelTypeEx", cvtRet);
                logErr("MV_CC_ConvertPixelTypeEx", cvtRet);
            }
        }
        else if (px == PixelType_Gvsp_BayerBG8 && isBayer8(px)) {
            const std::size_t needed = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
            if (bytes >= needed) {
                f.format = PixelFormat::BayerBG8;
                f.channels = 1;
                f.stride = static_cast<std::size_t>(w);
                f.data.assign(src, src + needed);
                ok = true;
            }
            else {
                setLastError("grab: truncated BayerBG8 frame");
            }
        }
        else {
            setLastError("grab: unsupported pixel format and ConvertPixelTypeEx unavailable");
        }

        releaseBuffer();
        if (!ok) return false;

        out = std::move(f);
        return true;

#elif defined(AOI_MOCK_MODE)
        (void)timeoutMs;
        std::lock_guard<std::mutex> lock(opMutex_);
        if (!grabbing_) return false;

        constexpr int W = 1920;
        constexpr int H = 1080;
        static std::uint64_t mockId = 0;

        Frame f;
        f.width = W;
        f.height = H;
        f.format = PixelFormat::Bgr8;
        f.channels = 3;
        f.stride = static_cast<std::size_t>(W) * 3u;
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

    void HikCamera::closeLocked() {
#ifdef AOI_WITH_HIKROBOT
        if (!mvs().loaded()) {
            handle_ = nullptr;
            grabbing_ = false;
            sdkInitialized_ = false;
            return;
        }
        if (handle_) {
            if (grabbing_) {
                if (mvs().StopGrabbing) {
                    const int r = mvs().StopGrabbing(handle_);
                    if (r != MV_OK) logErr("MV_CC_StopGrabbing", r);
                }
                grabbing_ = false;
            }
            if (mvs().CloseDevice) {
                const int r1 = mvs().CloseDevice(handle_);
                if (r1 != MV_OK) logErr("MV_CC_CloseDevice", r1);
            }
            if (mvs().DestroyHandle) {
                const int r2 = mvs().DestroyHandle(handle_);
                if (r2 != MV_OK) logErr("MV_CC_DestroyHandle", r2);
            }
            handle_ = nullptr;
        }
        if (sdkInitialized_) {
            releaseSdkInit();
            sdkInitialized_ = false;
        }
#elif defined(AOI_MOCK_MODE)
        grabbing_ = false;
        sdkInitialized_ = false;
#else
        handle_ = nullptr;
        grabbing_ = false;
        sdkInitialized_ = false;
#endif
    }

    void HikCamera::close() {
        std::lock_guard<std::mutex> lock(opMutex_);
        closeLocked();
    }

} // namespace aoi

extern "C" void HikCamera_InjectMvsSdkForTesting(const MvsFnTable* table) {
#ifdef AOI_WITH_HIKROBOT
    if (!table) {
        aoi::mvs() = aoi::MvsSdk{};
        return;
    }
    aoi::MvsSdk& sdk = aoi::mvs();
    sdk.module = reinterpret_cast<HMODULE>(static_cast<uintptr_t>(1));
    sdk.injected = true;
    sdk.Initialize = table->Initialize;
    sdk.Finalize = table->Finalize;
    sdk.EnumDevices = table->EnumDevices;
    sdk.CreateHandle = table->CreateHandle;
    sdk.DestroyHandle = table->DestroyHandle;
    sdk.OpenDevice = table->OpenDevice;
    sdk.CloseDevice = table->CloseDevice;
    sdk.StartGrabbing = table->StartGrabbing;
    sdk.StopGrabbing = table->StopGrabbing;
    sdk.GetImageBuffer = table->GetImageBuffer;
    sdk.FreeImageBuffer = table->FreeImageBuffer;
    sdk.SetEnumValue = table->SetEnumValue;
    sdk.SetIntValue = table->SetIntValue;
    sdk.SetFloatValue = table->SetFloatValue;
    sdk.SetBoolValue = table->SetBoolValue;
    sdk.GetIntValue = table->GetIntValue;
    sdk.ConvertPixelTypeEx = table->ConvertPixelTypeEx;
    sdk.GetOptimalPacketSize = nullptr;
    sdk.SetImageNodeNum = nullptr;
#else
    (void)table;
#endif
}