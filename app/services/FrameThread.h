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
