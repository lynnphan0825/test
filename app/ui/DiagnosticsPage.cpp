#include "DiagnosticsPage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QDateTime>

#include "LanguageManager.h"

DiagnosticsPage::DiagnosticsPage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(24);
    layout->setContentsMargins(24, 24, 24, 24);

    auto* statusLayout = new QVBoxLayout();
    statusLayout->setSpacing(16);

    sourceCaption_ = createCaptionLabel("diag.camera_source");
    sourceLabel_ = createValueLabel();
    statusLayout->addWidget(sourceCaption_);
    statusLayout->addWidget(sourceLabel_);

    resolutionCaption_ = createCaptionLabel("diag.resolution");
    resolutionLabel_ = createValueLabel();
    statusLayout->addWidget(resolutionCaption_);
    statusLayout->addWidget(resolutionLabel_);

    fpsCaption_ = createCaptionLabel("diag.input_fps");
    fpsLabel_ = createValueLabel();
    statusLayout->addWidget(fpsCaption_);
    statusLayout->addWidget(fpsLabel_);

    framesCaption_ = createCaptionLabel("diag.frames_received");
    framesLabel_ = createValueLabel();
    statusLayout->addWidget(framesCaption_);
    statusLayout->addWidget(framesLabel_);

    layout->addLayout(statusLayout);

    logEdit_ = new QPlainTextEdit(this);
    logEdit_->setReadOnly(true);
    logEdit_->setMinimumHeight(200);
    layout->addWidget(logEdit_, 1);

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(16);

    simulatePassButton_ = new QPushButton(this);
    simulatePassButton_->setObjectName("simulatePassButton");
    simulatePassButton_->setMinimumHeight(48);
    simulatePassButton_->setMinimumWidth(120);
    connect(simulatePassButton_, &QPushButton::clicked, this, &DiagnosticsPage::simulatePassRequested);

    simulateFailButton_ = new QPushButton(this);
    simulateFailButton_->setObjectName("simulateFailButton");
    simulateFailButton_->setMinimumHeight(48);
    simulateFailButton_->setMinimumWidth(120);
    connect(simulateFailButton_, &QPushButton::clicked, this, &DiagnosticsPage::simulateFailRequested);

    buttonLayout->addWidget(simulatePassButton_);
    buttonLayout->addWidget(simulateFailButton_);
    buttonLayout->addStretch();

    layout->addLayout(buttonLayout);

    retranslate();
    renderValues();
}

void DiagnosticsPage::setCameraSource(const QString& source) {
    camSource_ = source;
    renderValues();
}

void DiagnosticsPage::setResolution(const QString& resolution) {
    camResolution_ = resolution;
    renderValues();
}

void DiagnosticsPage::setInputFps(double fps) {
    inputFps_ = fps;
    renderValues();
}

void DiagnosticsPage::setFramesReceived(quint64 count) {
    framesReceived_ = count;
    renderValues();
}

void DiagnosticsPage::appendLog(const QString& level, const QString& message) {
    const QString timestamp = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    logEdit_->appendPlainText(QString("[%1] [%2] %3").arg(timestamp, level, message));
}

void DiagnosticsPage::retranslate() {
    auto& lm = LanguageManager::instance();
    sourceCaption_->setText(lm.text("diag.camera_source"));
    resolutionCaption_->setText(lm.text("diag.resolution"));
    fpsCaption_->setText(lm.text("diag.input_fps"));
    framesCaption_->setText(lm.text("diag.frames_received"));
    logEdit_->setPlaceholderText(lm.text("diag.log"));
    simulatePassButton_->setText(lm.text("diag.simulate_pass"));
    simulateFailButton_->setText(lm.text("diag.simulate_fail"));
    renderValues();
}

void DiagnosticsPage::renderValues() {
    auto& lm = LanguageManager::instance();
    sourceLabel_->setText(camSource_);
    resolutionLabel_->setText(camResolution_);
    fpsLabel_->setText(QString::number(inputFps_, 'f', 1) + " " + lm.text("unit.fps"));
    framesLabel_->setText(QString::number(framesReceived_));
}

QLabel* DiagnosticsPage::createCaptionLabel(const QString& key) {
    auto* label = new QLabel(key, this);
    label->setObjectName("sectionLabel");
    return label;
}

QLabel* DiagnosticsPage::createValueLabel() {
    auto* label = new QLabel(this);
    label->setObjectName("valueLabel");
    return label;
}
