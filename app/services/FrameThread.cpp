#include "FrameThread.h"

#include <memory>

#include "aoi/FileCamera.h"

#if defined(AOI_WITH_HIKROBOT) || defined(AOI_MOCK_MODE)
#include "aoi/hal/HikCamera.h"
#endif
namespace {

QImage toQImage(const aoi::Frame& frame) {
    if (frame.empty()) {
        return {};
    }

    const int stride = static_cast<int>(frame.stride);
    switch (frame.format) {
    case aoi::PixelFormat::Bgr8:
        return QImage(frame.data.data(), frame.width, frame.height, stride, QImage::Format_BGR888).copy();
    case aoi::PixelFormat::Mono8:
        return QImage(frame.data.data(), frame.width, frame.height, stride, QImage::Format_Grayscale8).copy();
    case aoi::PixelFormat::BayerBG8:
        return QImage(frame.data.data(), frame.width, frame.height, stride, QImage::Format_Grayscale8).copy();
    default:
        return {};
    }
}

std::unique_ptr<aoi::ICamera> makeCamera(const aoi::CameraConfig& cfg) {
    if (cfg.source == "gigE") {
#if defined(AOI_WITH_HIKROBOT) || defined(AOI_MOCK_MODE)
        return std::make_unique<aoi::HikCamera>();
#else
        return nullptr;
#endif
    }
    return std::make_unique<aoi::FileCamera>();
}

QString cameraLastError(aoi::ICamera* cam) {
    if (!cam) return {};
    if (auto* file = dynamic_cast<aoi::FileCamera*>(cam)) {
        const std::string err = file->lastError();
        return err.empty() ? QString() : QString::fromStdString(err);
    }
#if defined(AOI_WITH_HIKROBOT) || defined(AOI_MOCK_MODE)
    if (auto* hik = dynamic_cast<aoi::HikCamera*>(cam)) {
        const std::string err = hik->lastError();
        return err.empty() ? QString() : QString::fromStdString(err);
    }
#endif
    return {};
}

// Reconnect policy: a hardware camera that fails to open is retried up to
// kMaxConnectRetries times, waiting 1 s, 2 s, 3 s between attempts; after that
// the thread gives up (failed + connected(false)) and waits for the user to
// press Apply on the Settings page (applyConfig restarts run()).
constexpr int kMaxConnectRetries = 3;
constexpr int kRetryDelayMs[kMaxConnectRetries] = { 1000, 2000, 3000 };
// Consecutive grab() failures before the link is treated as lost and the
// camera is reopened (single dropped frames or lost packets do not count).
constexpr int kGrabFailBeforeReconnect = 3;
constexpr int kGrabFailSleepMs = 200;

// Sleep in short slices so requestStop() does not wait out a full backoff.
bool sleepInterruptible(const std::atomic_bool& stop, int ms) {
    constexpr int kSliceMs = 50;
    for (int waited = 0; waited < ms; waited += kSliceMs) {
        if (stop.load()) return false;
        const int slice = (ms - waited) < kSliceMs ? (ms - waited) : kSliceMs;
        QThread::msleep(static_cast<unsigned long>(slice));
    }
    return !stop.load();
}

} // namespace

FrameThread::FrameThread(aoi::CameraConfig cfg, QObject* parent)
    : QThread(parent), cfg_(std::move(cfg)) {}

FrameThread::~FrameThread() {
    requestStop();
    wait();
}

void FrameThread::requestStop() { stop_.store(true); }

void FrameThread::run() {
    fprintf(stderr, "[FrameThread] run() start: source=%s ip=%s filePattern=%s cropMode=%d cropPct=%d\n", cfg_.source.c_str(), cfg_.ip.c_str(), cfg_.filePattern.c_str(), cfg_.cropMode, cfg_.cropPct);
    auto camera = makeCamera(cfg_);
    if (!camera) {
        emit failed(QStringLiteral("camera source '%1' not available in this build")
                        .arg(QString::fromStdString(cfg_.source)));
        return;
    }

    const bool retryOpen = (cfg_.source == "gigE");
    const int maxRetries = retryOpen ? kMaxConnectRetries : 0;

    // Open the camera, retrying with a growing delay for hardware sources.
    // The file source (folder of images) fails immediately: retrying a missing
    // folder just delays the error.
    auto openWithRetries = [this, &camera, maxRetries]() -> bool {
        for (int attempt = 0; !stop_.load(); ++attempt) {
            if (camera->open(cfg_)) return true;

            QString detail = cameraLastError(camera.get());
            if (detail.isEmpty()) {
                detail = QStringLiteral("%1: failed to open").arg(QString::fromLatin1(camera->name()));
            }
            emit failed(detail);
            if (attempt >= maxRetries) {
                emit connected(false);
                return false;
            }
            const int delayMs = kRetryDelayMs[attempt];
            std::fprintf(stderr, "[FrameThread] open failed (%s) - retry %d/%d in %d ms\n",
                qUtf8Printable(detail), attempt + 1, maxRetries, delayMs);
            if (!sleepInterruptible(stop_, delayMs)) return false;
        }
        return false;
    };

    while (!stop_.load()) {
        if (!openWithRetries()) return;
        emit connected(true);

        aoi::Frame frame;
        int grabFailStreak = 0;
        QString lastGrabErr;
        bool linkLost = false;
        while (!stop_.load()) {
            if (!camera->grab(frame, 2000)) {
                const QString err = cameraLastError(camera.get());
                ++grabFailStreak;
                if (!err.isEmpty()) lastGrabErr = err;
                if (grabFailStreak >= kGrabFailBeforeReconnect) {
                    std::fprintf(stderr,
                        "[FrameThread] %d consecutive grab failures (%s) - link lost, reconnecting\n",
                        grabFailStreak, qUtf8Printable(lastGrabErr));
                    emit failed(QStringLiteral("camera link lost (%1); reconnecting").arg(lastGrabErr));
                    linkLost = true;
                    break;
                }
                if (!sleepInterruptible(stop_, kGrabFailSleepMs)) break;
                continue;
            }
            grabFailStreak = 0;
            lastGrabErr.clear();

            const QImage image = toQImage(frame);
            if (!image.isNull()) {
                emit frameReady(image, static_cast<quint64>(frame.frameId));
            }
        }

        camera->close();
        if (!linkLost) break; // stop requested
        // Loop back: openWithRetries() reopens with the 1/2/3 s backoff and gives
        // up with failed() + connected(false) when the camera stays unreachable.
    }
}

void FrameThread::applyConfig(aoi::CameraConfig cfg) {
    cfg_ = std::move(cfg);
    // BUG FIX (commit d827419-era): removed early-return; it prevented thread restart after MainWindow killed it via requestStop+wait

    // Signal run() to exit at the next stop_ check, wait for it, then restart
    // with the new cfg_. requestStop() + wait() is safe because the grab loop
    // checks stop_ each iteration (up to ~200 ms while the source is failing).
    requestStop();
    wait();
    stop_.store(false);

    start();
}
