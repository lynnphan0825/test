#include "CameraPage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>

#include "LanguageManager.h"

CameraPage::CameraPage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(24);
    layout->setContentsMargins(24, 24, 24, 24);

    auto* contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(24);

    auto* paramsLayout = new QVBoxLayout();
    paramsLayout->setSpacing(16);

    sourceCaption_ = createCaptionLabel("camera.source");
    sourceLabel_ = createValueLabel();
    paramsLayout->addWidget(sourceCaption_);
    paramsLayout->addWidget(sourceLabel_);

    ipCaption_ = createCaptionLabel("camera.ip");
    ipLabel_ = createValueLabel();
    paramsLayout->addWidget(ipCaption_);
    paramsLayout->addWidget(ipLabel_);

    exposureCaption_ = createCaptionLabel("camera.exposure");
    exposureLabel_ = createValueLabel();
    paramsLayout->addWidget(exposureCaption_);
    paramsLayout->addWidget(exposureLabel_);

    gainCaption_ = createCaptionLabel("camera.gain");
    gainLabel_ = createValueLabel();
    paramsLayout->addWidget(gainCaption_);
    paramsLayout->addWidget(gainLabel_);

    blackLevelCaption_ = createCaptionLabel("camera.black_level");
    blackLevelLabel_ = createValueLabel();
    paramsLayout->addWidget(blackLevelCaption_);
    paramsLayout->addWidget(blackLevelLabel_);

    frameRateCaption_ = createCaptionLabel("camera.frame_rate");
    frameRateLabel_ = createValueLabel();
    paramsLayout->addWidget(frameRateCaption_);
    paramsLayout->addWidget(frameRateLabel_);

    resolutionCaption_ = createCaptionLabel("camera.resolution");
    resolutionLabel_ = createValueLabel();
    paramsLayout->addWidget(resolutionCaption_);
    paramsLayout->addWidget(resolutionLabel_);

    tuningNote_ = new QLabel(this);
    tuningNote_->setObjectName("mutedLabel");
    tuningNote_->setWordWrap(true);
    paramsLayout->addWidget(tuningNote_);

    paramsLayout->addStretch();

    contentLayout->addLayout(paramsLayout, 1);

    preview_ = new FrameView(this);
    preview_->setMinimumSize(480, 360);
    contentLayout->addWidget(preview_, 2);

    layout->addLayout(contentLayout, 1);

    retranslate();
    renderValues();
}

void CameraPage::setCameraSource(const QString& source) {
    camSource_ = source;
    renderValues();
}

void CameraPage::setCameraIp(const QString& ip) {
    camIp_ = ip.isEmpty() ? "--" : ip;
    renderValues();
}

void CameraPage::setCameraExposure(int exposureUs) {
    camExposure_ = QString::number(exposureUs) + " μs";
    renderValues();
}

void CameraPage::setCameraGain(double gainDb) {
    camGain_ = QString::number(gainDb, 'f', 1) + " dB";
    renderValues();
}

void CameraPage::setCameraBlackLevel(int blackLevel) {
    camBlackLevel_ = QString::number(blackLevel);
    renderValues();
}

void CameraPage::setCameraFrameRate(double fps) {
    camFrameRate_ = QString::number(fps, 'f', 1) + " fps";
    renderValues();
}

void CameraPage::setCameraResolution(const QString& resolution) {
    camResolution_ = resolution;
    renderValues();
}

void CameraPage::setPreviewImage(const QImage& image) { preview_->setImage(image); }

void CameraPage::setPreviewState(FrameView::State state) { preview_->setState(state); }

void CameraPage::setHint(const QString& text) { preview_->setHint(text); }

void CameraPage::setOverlays(const QVector<FrameView::Overlay>& overlays) {
    preview_->setOverlays(overlays);
}

void CameraPage::retranslate() {
    auto& lm = LanguageManager::instance();
    sourceCaption_->setText(lm.text("camera.source"));
    ipCaption_->setText(lm.text("camera.ip"));
    exposureCaption_->setText(lm.text("camera.exposure"));
    gainCaption_->setText(lm.text("camera.gain"));
    blackLevelCaption_->setText(lm.text("camera.black_level"));
    frameRateCaption_->setText(lm.text("camera.frame_rate"));
    resolutionCaption_->setText(lm.text("camera.resolution"));
    tuningNote_->setText(lm.text("camera.tuning_note"));
    renderValues();
}

void CameraPage::renderValues() {
    sourceLabel_->setText(camSource_);
    ipLabel_->setText(camIp_);
    exposureLabel_->setText(camExposure_);
    gainLabel_->setText(camGain_);
    blackLevelLabel_->setText(camBlackLevel_);
    frameRateLabel_->setText(camFrameRate_);
    resolutionLabel_->setText(camResolution_);
}

QLabel* CameraPage::createCaptionLabel(const QString& key) {
    auto* label = new QLabel(key, this);
    label->setObjectName("sectionLabel");
    return label;
}

QLabel* CameraPage::createValueLabel() {
    auto* label = new QLabel(this);
    label->setObjectName("valueLabel");
    return label;
}
