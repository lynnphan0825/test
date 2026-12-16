#include "CameraPage.h"

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include "LanguageManager.h"

namespace {

    QFrame* createCameraCard(QWidget* parent) {
        auto* card = new QFrame(parent);
        card->setObjectName("camCard");
        return card;
    }

    QFrame* createCameraHairline(QWidget* parent) {
        auto* line = new QFrame(parent);
        line->setObjectName("camHairline");
        line->setFrameShape(QFrame::HLine);
        line->setFrameShadow(QFrame::Plain);
        return line;
    }

}  // namespace

CameraPage::CameraPage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");
    setProperty("role", "camera");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(0);
    layout->setContentsMargins(18, 16, 18, 16);

    auto* contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(16);

    // ------------------------------------------------------------------
    // Left telemetry column (fixed width so live preview gets max space)
    // ------------------------------------------------------------------
    auto* sideWidget = new QWidget(this);
    sideWidget->setObjectName("camSideColumn");
    sideWidget->setFixedWidth(340);

    auto* paramsLayout = new QVBoxLayout(sideWidget);
    paramsLayout->setContentsMargins(0, 0, 0, 0);
    paramsLayout->setSpacing(12);

    // Card 1: Connection & stream info (Key - Value rows)
    auto* connCard = createCameraCard(sideWidget);
    auto* connLayout = new QVBoxLayout(connCard);
    connLayout->setContentsMargins(14, 12, 14, 12);
    connLayout->setSpacing(8);

    sourceCaption_ = createCaptionLabel("camera.source");
    sourceLabel_ = createValueLabel();
    sourceLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);

    ipCaption_ = createCaptionLabel("camera.ip");
    ipLabel_ = createValueLabel();
    ipLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);

    resolutionCaption_ = createCaptionLabel("camera.resolution");
    resolutionLabel_ = createValueLabel();
    resolutionLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto addRow = [connLayout](QLabel* cap, QLabel* val) {
        auto* row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);
        row->addWidget(cap, 0, Qt::AlignTop);
        row->addWidget(val, 1);
        connLayout->addLayout(row);
        };

    addRow(sourceCaption_, sourceLabel_);
    connLayout->addWidget(createCameraHairline(connCard));
    addRow(ipCaption_, ipLabel_);
    connLayout->addWidget(createCameraHairline(connCard));
    addRow(resolutionCaption_, resolutionLabel_);
    paramsLayout->addWidget(connCard);

    // Card 2: Sensor / acquisition metrics (2x2 grid)
    auto* sensorCard = createCameraCard(sideWidget);
    auto* sensorGrid = new QGridLayout(sensorCard);
    sensorGrid->setContentsMargins(12, 12, 12, 12);
    sensorGrid->setSpacing(8);
    sensorGrid->setColumnStretch(0, 1);
    sensorGrid->setColumnStretch(1, 1);

    exposureCaption_ = createCaptionLabel("camera.exposure");
    exposureLabel_ = createValueLabel();
    frameRateCaption_ = createCaptionLabel("camera.frame_rate");
    frameRateLabel_ = createValueLabel();
    gainCaption_ = createCaptionLabel("camera.gain");
    gainLabel_ = createValueLabel();
    blackLevelCaption_ = createCaptionLabel("camera.black_level");
    blackLevelLabel_ = createValueLabel();

    auto makeTile = [sensorCard](QLabel* cap, QLabel* val) {
        auto* tile = new QFrame(sensorCard);
        tile->setObjectName("camMetricTile");
        cap->setObjectName("camTileCaption");
        val->setObjectName("camTileValue");
        val->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        val->setWordWrap(false);

        auto* v = new QVBoxLayout(tile);
        v->setContentsMargins(10, 8, 10, 8);
        v->setSpacing(3);
        v->addWidget(cap);
        v->addWidget(val);
        return tile;
        };

    sensorGrid->addWidget(makeTile(exposureCaption_, exposureLabel_), 0, 0);
    sensorGrid->addWidget(makeTile(frameRateCaption_, frameRateLabel_), 0, 1);
    sensorGrid->addWidget(makeTile(gainCaption_, gainLabel_), 1, 0);
    sensorGrid->addWidget(makeTile(blackLevelCaption_, blackLevelLabel_), 1, 1);
    paramsLayout->addWidget(sensorCard);

    // Info callout note
    auto* noteBox = new QFrame(sideWidget);
    noteBox->setObjectName("camNoteBox");
    auto* noteLayout = new QVBoxLayout(noteBox);
    noteLayout->setContentsMargins(12, 10, 12, 10);
    noteLayout->setSpacing(0);
    tuningNote_ = new QLabel(noteBox);
    tuningNote_->setObjectName("camNoteLabel");
    tuningNote_->setWordWrap(true);
    noteLayout->addWidget(tuningNote_);
    paramsLayout->addWidget(noteBox);

    paramsLayout->addStretch(1);
    contentLayout->addWidget(sideWidget);

    // ------------------------------------------------------------------
    // Right live preview card
    // ------------------------------------------------------------------
    auto* previewCard = new QFrame(this);
    previewCard->setObjectName("camPreviewCard");
    auto* previewLayout = new QVBoxLayout(previewCard);
    previewLayout->setContentsMargins(6, 6, 6, 6);
    previewLayout->setSpacing(0);

    preview_ = new FrameView(previewCard);
    preview_->setMinimumSize(480, 360);
    previewLayout->addWidget(preview_);

    contentLayout->addWidget(previewCard, 1);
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
    label->setObjectName("camKeyLabel");
    return label;
}

QLabel* CameraPage::createValueLabel() {
    auto* label = new QLabel(this);
    label->setObjectName("camValueLabel");
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    label->setWordWrap(true);
    return label;
}