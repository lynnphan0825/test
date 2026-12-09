#include "SettingsPage.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include "AppLogger.h"
#include "LanguageManager.h"

SettingsPage::SettingsPage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(16);
    layout->setContentsMargins(24, 24, 24, 24);

    title_ = new QLabel(this);
    title_->setObjectName("sectionLabel");
    layout->addWidget(title_);

    auto* form = new QFormLayout();
    form->setSpacing(12);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    connectionLabel_ = new QLabel(this);
    connectionCombo_ = new QComboBox(this);
    connectionCombo_->addItem("file", "file");
    connectionCombo_->addItem("GigE (MV-CS200-10GC)", "gigE");
    connectionCombo_->addItem("USB3", "usb3");
    form->addRow(connectionLabel_, connectionCombo_);

    modelLabel_ = new QLabel(this);
    modelCombo_ = new QComboBox(this);
    modelCombo_->addItem("Hikrobot MV-CS200-10GC", "MV-CS200-10GC");
    modelCombo_->addItem("Hikvision Generic GigE", "Generic-GigE");
    form->addRow(modelLabel_, modelCombo_);

    ipLabel_ = new QLabel(this);
    ipEdit_ = new QLineEdit("192.168.1.100", this);
    form->addRow(ipLabel_, ipEdit_);

    exposureLabel_ = new QLabel(this);
    exposureSpin_ = new QSpinBox(this);
    exposureSpin_->setRange(1, 1000000);
    exposureSpin_->setSuffix(" us");
    exposureSpin_->setValue(20000);
    form->addRow(exposureLabel_, exposureSpin_);

    gainLabel_ = new QLabel(this);
    gainSpin_ = new QDoubleSpinBox(this);
    gainSpin_->setRange(0.0, 30.0);
    gainSpin_->setSuffix(" dB");
    gainSpin_->setValue(0.0);
    gainSpin_->setSingleStep(0.5);
    form->addRow(gainLabel_, gainSpin_);

    blackLevelLabel_ = new QLabel(this);
    blackLevelSpin_ = new QSpinBox(this);
    blackLevelSpin_->setRange(0, 255);
    blackLevelSpin_->setValue(0);
    form->addRow(blackLevelLabel_, blackLevelSpin_);

    frameRateLabel_ = new QLabel(this);
    frameRateSpin_ = new QDoubleSpinBox(this);
    frameRateSpin_->setRange(0.1, 60.0);
    frameRateSpin_->setSuffix(" fps");
    frameRateSpin_->setValue(5.0);
    frameRateSpin_->setSingleStep(0.5);
    form->addRow(frameRateLabel_, frameRateSpin_);

    cropModeLabel_ = new QLabel(this);
    cropModeCombo_ = new QComboBox(this);
    cropModeCombo_->addItem("Off", 0);
    cropModeCombo_->addItem("Hardware (sensor ROI)", 1);
    cropModeCombo_->addItem("Software (Qt crop)", 2);
    cropModeCombo_->setCurrentIndex(0); // default: Off (slider hidden)
    form->addRow(cropModeLabel_, cropModeCombo_);

    cropPctLabel_ = new QLabel(this);
    auto* cropRow = new QWidget(this);
    auto* cropLayout = new QHBoxLayout(cropRow);
    cropLayout->setContentsMargins(0, 0, 0, 0);
    cropLayout->setSpacing(8);
    cropPctSlider_ = new QSlider(Qt::Horizontal, this);
    cropPctSlider_->setRange(50, 100);
    cropPctSlider_->setSingleStep(1);
    cropPctSlider_->setPageStep(5);
    cropPctSlider_->setValue(100);
    cropPctSlider_->setTickPosition(QSlider::TicksBelow);
    cropPctSlider_->setTickInterval(10);
    cropPctSlider_->setMinimumWidth(200);
    cropPctValueLabel_ = new QLabel("100%", this);
    cropPctValueLabel_->setMinimumWidth(48);
    cropLayout->addWidget(cropPctSlider_, 1);
    cropLayout->addWidget(cropPctValueLabel_);
    form->addRow(cropPctLabel_, cropRow);

    connect(cropPctSlider_, &QSlider::valueChanged, this, [this](int v) {
        cropPctValueLabel_->setText(QString::number(v) + "%");
    });

    // Hide the crop% row when mode is "Off" (idx 0). Show for idx 1/2.
    auto updateCropRowVisibility = [this, cropRow]() {
        const bool showRow = cropModeCombo_->currentIndex() != 0;
        cropPctLabel_->setVisible(showRow);
        cropRow->setVisible(showRow);
    };
    connect(cropModeCombo_, qOverload<int>(&QComboBox::currentIndexChanged), this, updateCropRowVisibility);
    updateCropRowVisibility();

    layout->addLayout(form);

    auto* buttonRow = new QHBoxLayout();
    applyButton_ = new QPushButton(this);
    applyButton_->setMinimumHeight(40);
    applyButton_->setMinimumWidth(140);
    buttonRow->addWidget(applyButton_);
    buttonRow->addStretch();
    layout->addLayout(buttonRow);
    layout->addStretch();

    connect(applyButton_, &QPushButton::clicked, this, [this]() {
        emit applyRequested(
            connectionCombo_->currentData().toString(),
            modelCombo_->currentData().toString(),
            ipEdit_->text(),
            exposureSpin_->value(),
            gainSpin_->value(),
            blackLevelSpin_->value(),
            frameRateSpin_->value(),
            cropModeCombo_->currentData().toInt(),
            cropPctSlider_->value());
        AppLogger::instance().info("Settings applied");
    });

    retranslate();
}

void SettingsPage::setConnectionType(const QString& type) {
    int idx = connectionCombo_->findData(type);
    if (idx >= 0) connectionCombo_->setCurrentIndex(idx);
}

void SettingsPage::setCameraModel(const QString& model) {
    int idx = modelCombo_->findData(model);
    if (idx >= 0) modelCombo_->setCurrentIndex(idx);
}

void SettingsPage::setCameraIp(const QString& ip) {
    ipEdit_->setText(ip);
}

void SettingsPage::setExposure(int us) {
    exposureSpin_->setValue(us);
}

void SettingsPage::setGain(double db) {
    gainSpin_->setValue(db);
}

void SettingsPage::setBlackLevel(int level) {
    blackLevelSpin_->setValue(level);
}

void SettingsPage::setFrameRate(double fps) {
    frameRateSpin_->setValue(fps);
}

void SettingsPage::setCropPct(int pct) {
    cropPctSlider_->setValue(pct);
}

void SettingsPage::setCropMode(int mode) {
    int idx = cropModeCombo_->findData(mode);
    if (idx >= 0) cropModeCombo_->setCurrentIndex(idx);
}

void SettingsPage::retranslate() {
    auto& lm = LanguageManager::instance();
    title_->setText(lm.text("settings.title"));
    connectionLabel_->setText(lm.text("camera.connection"));
    modelLabel_->setText(lm.text("camera.model"));
    ipLabel_->setText(lm.text("camera.ip"));
    exposureLabel_->setText(lm.text("camera.exposure"));
    gainLabel_->setText(lm.text("camera.gain"));
    blackLevelLabel_->setText(lm.text("camera.black_level"));
    frameRateLabel_->setText(lm.text("camera.frame_rate"));
    cropModeLabel_->setText(lm.text("camera.crop_mode"));
    cropPctLabel_->setText(lm.text("camera.crop_pct"));
    applyButton_->setText(lm.text("settings.apply"));
}
