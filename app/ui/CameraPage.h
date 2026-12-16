#pragma once

#include <QFrame>
#include <QLabel>

#include "FrameView.h"

class CameraPage : public QFrame {
    Q_OBJECT

public:
    explicit CameraPage(QWidget* parent = nullptr);

    void setCameraSource(const QString& source);
    void setCameraIp(const QString& ip);
    void setCameraExposure(int exposureUs);
    void setCameraGain(double gainDb);
    void setCameraBlackLevel(int blackLevel);
    void setCameraFrameRate(double fps);
    void setCameraResolution(const QString& resolution);
    void setPreviewImage(const QImage& image);
    void setPreviewState(FrameView::State state);
    void setHint(const QString& text);
    void setOverlays(const QVector<FrameView::Overlay>& overlays);
    void retranslate();

private:
    QLabel* createCaptionLabel(const QString& key);
    QLabel* createValueLabel();
    void renderValues();

    FrameView* preview_ = nullptr;
    QLabel* sourceCaption_ = nullptr;
    QLabel* sourceLabel_ = nullptr;
    QLabel* ipCaption_ = nullptr;
    QLabel* ipLabel_ = nullptr;
    QLabel* exposureCaption_ = nullptr;
    QLabel* exposureLabel_ = nullptr;
    QLabel* gainCaption_ = nullptr;
    QLabel* gainLabel_ = nullptr;
    QLabel* blackLevelCaption_ = nullptr;
    QLabel* blackLevelLabel_ = nullptr;
    QLabel* frameRateCaption_ = nullptr;
    QLabel* frameRateLabel_ = nullptr;
    QLabel* resolutionCaption_ = nullptr;
    QLabel* resolutionLabel_ = nullptr;
    QLabel* tuningNote_ = nullptr;

    QString camSource_ = "--";
    QString camIp_ = "--";
    QString camExposure_ = "--";
    QString camGain_ = "--";
    QString camBlackLevel_ = "--";
    QString camFrameRate_ = "--";
    QString camResolution_ = "--";
};
