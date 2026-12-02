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
            frameRateSpin_->value());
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
    applyButton_->setText(lm.text("settings.apply"));
}
