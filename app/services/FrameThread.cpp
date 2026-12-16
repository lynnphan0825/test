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

    if (!camera->open(cfg_)) {
        QString detail = cameraLastError(camera.get());
        if (detail.isEmpty()) {
            detail = QStringLiteral("%1: failed to open").arg(QString::fromLatin1(camera->name()));
        }
        emit failed(detail);
        emit connected(false);
        return;
    }

    emit connected(true);

    aoi::Frame frame;
    QString lastError;
    int failStreak = 0;
    while (!stop_.load()) {
        if (!camera->grab(frame, 2000)) {
            const QString err = cameraLastError(camera.get());
            ++failStreak;
            // A persistent failure must not flood the log: report a new message
            // immediately, then repeat the same one only every 50 attempts.
            if (!err.isEmpty() && (err != lastError || failStreak % 50 == 0)) {
                emit failed(err);
                lastError = err;
            }
            QThread::msleep(200);
            continue;
        }
        lastError.clear();
        failStreak = 0;
        const QImage image = toQImage(frame);
        if (!image.isNull()) {
            emit frameReady(image, static_cast<quint64>(frame.frameId));
        };
    }

    camera->close();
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
