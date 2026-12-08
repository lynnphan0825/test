#pragma once

#include <QImage>
#include <QThread>
#include <atomic>

#include "aoi/CameraConfig.h"

class FrameThread final : public QThread {
    Q_OBJECT

public:
    explicit FrameThread(aoi::CameraConfig cfg, QObject* parent = nullptr);
    ~FrameThread() override;

    void requestStop();

    // Apply a new config: stops the run loop, swaps cfg_, restarts.
    // Safe to call from the GUI thread. Returns once the new camera is open
    // (or failed). Emits connected(true/false) accordingly.
    void applyConfig(aoi::CameraConfig cfg);

signals:
    void frameReady(QImage image, quint64 frameId);
    void failed(QString message);
    void connected(bool ok);

protected:
    void run() override;

private:
    aoi::CameraConfig cfg_;
    std::atomic_bool stop_{false};
};
