#include "SettingsPage.h"

#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include "AppLogger.h"
#include "LanguageManager.h"

namespace {

    QFrame* createSettingsHairline(QWidget* parent) {
        auto* line = new QFrame(parent);
        line->setObjectName("settingsHairline");
        line->setFrameShape(QFrame::HLine);
        line->setFrameShadow(QFrame::Plain);
        return line;
    }

    QLabel* createFormCaption(QWidget* parent) {
        auto* label = new QLabel(parent);
        label->setObjectName("settingsFieldLabel");
        return label;
    }

}  // namespace

SettingsPage::SettingsPage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");
    setProperty("role", "settings");

    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(24, 22, 24, 22);
    outerLayout->setSpacing(0);

    auto* settingsCard = new QFrame(this);
    settingsCard->setObjectName("settingsCard");
    settingsCard->setMinimumWidth(520);
    settingsCard->setMaximumWidth(780);

    auto* cardLayout = new QVBoxLayout(settingsCard);
    cardLayout->setContentsMargins(1, 1, 1, 1);
    cardLayout->setSpacing(0);

    auto* header = new QFrame(settingsCard);
    header->setObjectName("settingsHeader");
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(20, 14, 20, 14);
    title_ = new QLabel(header);
    title_->setObjectName("settingsTitle");
    headerLayout->addWidget(title_);
    headerLayout->addStretch(1);
    cardLayout->addWidget(header);

    auto* body = new QWidget(settingsCard);
    body->setObjectName("settingsBody");
    auto* form = new QFormLayout(body);
    form->setContentsMargins(22, 18, 22, 18);
    form->setHorizontalSpacing(20);
    form->setVerticalSpacing(12);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    // Group 1: Connection
    connectionLabel_ = createFormCaption(body);
    connectionCombo_ = new QComboBox(body);
    connectionCombo_->addItem("file", "file");
    connectionCombo_->addItem("GigE (MV-CS200-10GC)", "gigE");
    connectionCombo_->addItem("USB3", "usb3");
    form->addRow(connectionLabel_, connectionCombo_);

    modelLabel_ = createFormCaption(body);
    modelCombo_ = new QComboBox(body);
    modelCombo_->addItem("Hikrobot MV-CS200-10GC", "MV-CS200-10GC");
    modelCombo_->addItem("Hikvision Generic GigE", "Generic-GigE");
    form->addRow(modelLabel_, modelCombo_);

    ipLabel_ = createFormCaption(body);
    ipEdit_ = new QLineEdit("192.168.100.10", body);
    form->addRow(ipLabel_, ipEdit_);

    packetSizeLabel_ = createFormCaption(body);
    packetSizeCombo_ = new QComboBox(body);
    packetSizeCombo_->addItem(tr("Auto (Optimal)"), 0);
    packetSizeCombo_->addItem(tr("1500 bytes (Standard)"), 1500);
    packetSizeCombo_->addItem(tr("4096 bytes"), 4096);
    packetSizeCombo_->addItem(tr("8192 bytes (Jumbo)"), 8192);
    packetSizeCombo_->addItem(tr("9000 bytes (Jumbo)"), 9000);
    form->addRow(packetSizeLabel_, packetSizeCombo_);

    form->addRow(createSettingsHairline(body));

    // Group 2: Sensor / Acquisition
    exposureLabel_ = createFormCaption(body);
    exposureSpin_ = new QSpinBox(body);
    exposureSpin_->setRange(1, 1000000);
    exposureSpin_->setSuffix(" us");
    exposureSpin_->setValue(480000);
    form->addRow(exposureLabel_, exposureSpin_);

    gainLabel_ = createFormCaption(body);
    gainSpin_ = new QDoubleSpinBox(body);
    gainSpin_->setRange(0.0, 30.0);
    gainSpin_->setSuffix(" dB");
    gainSpin_->setValue(0.0);
    gainSpin_->setSingleStep(0.5);
    form->addRow(gainLabel_, gainSpin_);

    blackLevelLabel_ = createFormCaption(body);
    blackLevelSpin_ = new QSpinBox(body);
    blackLevelSpin_->setRange(0, 255);
    blackLevelSpin_->setValue(0);
    form->addRow(blackLevelLabel_, blackLevelSpin_);

    frameRateLabel_ = createFormCaption(body);
    frameRateSpin_ = new QDoubleSpinBox(body);
    frameRateSpin_->setRange(0.1, 60.0);
    frameRateSpin_->setSuffix(" fps");
    frameRateSpin_->setValue(5.0);
    frameRateSpin_->setSingleStep(0.5);
    form->addRow(frameRateLabel_, frameRateSpin_);

    autoWbCheck_ = new QCheckBox(tr("Auto White Balance (Once)"), body);
    autoWbCheck_->setObjectName("settingsCheck");
    autoWbCheck_->setChecked(true);
    form->addRow(QString(), autoWbCheck_);

    form->addRow(createSettingsHairline(body));

    // Group 3: Sensor Crop
    cropModeLabel_ = createFormCaption(body);
    cropModeCombo_ = new QComboBox(body);
    cropModeCombo_->addItem("Off", 0);
    cropModeCombo_->addItem("Hardware (sensor ROI)", 1);
    cropModeCombo_->setCurrentIndex(0);
    form->addRow(cropModeLabel_, cropModeCombo_);

    cropPctLabel_ = createFormCaption(body);
    auto* cropRow = new QWidget(body);
    cropRow->setObjectName("settingsSliderRow");
    auto* cropLayout = new QHBoxLayout(cropRow);
    cropLayout->setContentsMargins(0, 0, 0, 0);
    cropLayout->setSpacing(12);

    cropPctSlider_ = new QSlider(Qt::Horizontal, cropRow);
    cropPctSlider_->setRange(50, 100);
    cropPctSlider_->setSingleStep(1);
    cropPctSlider_->setPageStep(5);
    cropPctSlider_->setValue(100);
    cropPctSlider_->setTickPosition(QSlider::NoTicks);
    cropPctSlider_->setMinimumWidth(200);

    cropPctValueLabel_ = new QLabel("100%", cropRow);
    cropPctValueLabel_->setObjectName("cropPctPill");
    cropPctValueLabel_->setAlignment(Qt::AlignCenter);
    cropPctValueLabel_->setMinimumWidth(54);

    cropLayout->addWidget(cropPctSlider_, 1);
    cropLayout->addWidget(cropPctValueLabel_);
    form->addRow(cropPctLabel_, cropRow);

    const int cropPctRow = form->rowCount() - 1;
    connect(cropPctSlider_, &QSlider::valueChanged, this, [this](int v) {
        cropPctValueLabel_->setText(QString::number(v) + "%");
        });

    auto updateCropRowVisibility = [this, form, cropPctRow]() {
        const bool showRow = cropModeCombo_->currentIndex() != 0;
        form->setRowVisible(cropPctRow, showRow);
        };
    connect(cropModeCombo_, qOverload<int>(&QComboBox::currentIndexChanged), this, updateCropRowVisibility);
    updateCropRowVisibility();

    auto updateConnectionFields = [this]() {
        const QString src = connectionCombo_->currentData().toString().toLower();
        const bool isGige = (src == QLatin1String("gige"));
        ipEdit_->setEnabled(isGige);
        packetSizeCombo_->setEnabled(isGige);
        };
    connect(connectionCombo_, qOverload<int>(&QComboBox::currentIndexChanged), this, updateConnectionFields);
    updateConnectionFields();

    cardLayout->addWidget(body);

    auto* footer = new QFrame(settingsCard);
    footer->setObjectName("settingsFooter");
    auto* buttonRow = new QHBoxLayout(footer);
    buttonRow->setContentsMargins(20, 12, 20, 12);
    applyButton_ = new QPushButton(footer);
    applyButton_->setObjectName("applySettingsButton");
    applyButton_->setCursor(Qt::PointingHandCursor);
    buttonRow->addStretch(1);
    buttonRow->addWidget(applyButton_);
    cardLayout->addWidget(footer);

    auto* centerRow = new QHBoxLayout();
    centerRow->setContentsMargins(0, 0, 0, 0);
    centerRow->addStretch(1);
    centerRow->addWidget(settingsCard, 100);
    centerRow->addStretch(1);

    outerLayout->addLayout(centerRow);
    outerLayout->addStretch(1);

    connect(applyButton_, &QPushButton::clicked, this, [this]() {
        emit applyRequested(
            connectionCombo_->currentData().toString(),
            modelCombo_->currentData().toString(),
            ipEdit_->text().trimmed(),
            exposureSpin_->value(),
            gainSpin_->value(),
            blackLevelSpin_->value(),
            frameRateSpin_->value(),
            cropModeCombo_->currentData().toInt(),
            cropPctSlider_->value(),
            autoWbCheck_->isChecked(),
            packetSizeCombo_->currentData().toInt());
        AppLogger::instance().info("Settings applied");
        });

    retranslate();
}

void SettingsPage::setConnectionType(const QString& type) {
    for (int i = 0; i < connectionCombo_->count(); ++i) {
        if (connectionCombo_->itemData(i).toString().compare(type, Qt::CaseInsensitive) == 0) {
            connectionCombo_->setCurrentIndex(i);
            return;
        }
    }
}

void SettingsPage::setCameraModel(const QString& model) {
    int idx = modelCombo_->findData(model);
    if (idx >= 0) modelCombo_->setCurrentIndex(idx);
}

void SettingsPage::setCameraIp(const QString& ip) {
    ipEdit_->setText(ip);
}

void SettingsPage::setGigePacketSize(int bytes) {
    int idx = packetSizeCombo_->findData(bytes);
    if (idx >= 0) packetSizeCombo_->setCurrentIndex(idx);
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

void SettingsPage::setAutoWhiteBalanceOnce(bool enabled) {
    autoWbCheck_->setChecked(enabled);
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
    packetSizeLabel_->setText(tr("GigE Packet Size"));
    exposureLabel_->setText(lm.text("camera.exposure"));
    gainLabel_->setText(lm.text("camera.gain"));
    blackLevelLabel_->setText(lm.text("camera.black_level"));
    frameRateLabel_->setText(lm.text("camera.frame_rate"));
    cropModeLabel_->setText(lm.text("camera.crop_mode"));
    cropPctLabel_->setText(lm.text("camera.crop_pct"));
    applyButton_->setText(lm.text("settings.apply"));
}