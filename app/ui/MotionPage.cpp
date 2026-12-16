#include "MotionPage.h"

#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

#include "AppLogger.h"
#include "LanguageManager.h"

namespace {

    QFrame* makeMotionHairline(QWidget* parent) {
        auto* line = new QFrame(parent);
        line->setObjectName("motionHairline");
        line->setFrameShape(QFrame::HLine);
        line->setFrameShadow(QFrame::Plain);
        return line;
    }

}  // namespace

MotionPage::MotionPage(QWidget* parent) : QFrame(parent) {
    setObjectName("pageFrame");
    setProperty("role", "motion");

    setupUi();
    retranslate();

    auto& ms = MotionService::instance();
    connect(&ms, &MotionService::axesChanged, this, &MotionPage::refreshAxes);
    connect(&ms, &MotionService::positionChanged, this, &MotionPage::onPositionChanged);
    connect(&ms, &MotionService::stateChanged, this, &MotionPage::onMotionStateChanged);

    if (!ms.initialize()) {
        statusLabel_->setText(tr("Backend: Disconnected"));
        statusLabel_->setProperty("state", "disconnected");
        statusLabel_->style()->unpolish(statusLabel_);
        statusLabel_->style()->polish(statusLabel_);

        errorLabel_->setText(ms.lastError().isEmpty()
            ? tr("Motion backend not available - check Diagnostics tab for logs")
            : ms.lastError());
        errorLabel_->setVisible(true);
    }
    else {
        errorLabel_->setVisible(false);
    }
    refreshAxes();
    refreshStatus();
}

void MotionPage::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setSpacing(14);
    root->setContentsMargins(20, 18, 20, 18);

    // ------------------------------------------------------------------
    // 1. Top Header Bar
    // ------------------------------------------------------------------
    auto* topBar = new QFrame(this);
    topBar->setObjectName("motionTopBar");
    auto* topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(16, 12, 16, 12);
    topLayout->setSpacing(12);

    titleLabel_ = new QLabel(topBar);
    titleLabel_->setObjectName("motionTitle");
    statusLabel_ = new QLabel(topBar);
    statusLabel_->setObjectName("motionStatusPill");

    topLayout->addWidget(titleLabel_);
    topLayout->addStretch(1);
    topLayout->addWidget(statusLabel_);
    root->addWidget(topBar);

    // ------------------------------------------------------------------
    // 2. Error Banner (shown only on backend init error)
    // ------------------------------------------------------------------
    errorLabel_ = new QLabel(this);
    errorLabel_->setObjectName("motionErrorBanner");
    errorLabel_->setWordWrap(true);
    errorLabel_->setVisible(false);
    root->addWidget(errorLabel_);

    // ------------------------------------------------------------------
    // 3. Main 2-Card Workspace
    // ------------------------------------------------------------------
    auto* workspace = new QHBoxLayout();
    workspace->setSpacing(14);

    // --- Left Card: Axis Telemetry ---
    auto* statusCard = new QFrame(this);
    statusCard->setObjectName("motionCard");
    statusCard->setMinimumWidth(300);
    statusCard->setMaximumWidth(380);
    auto* statusCardLayout = new QVBoxLayout(statusCard);
    statusCardLayout->setContentsMargins(1, 1, 1, 1);
    statusCardLayout->setSpacing(0);

    auto* statusHeader = new QFrame(statusCard);
    statusHeader->setObjectName("motionCardHeader");
    auto* statusHeaderLayout = new QHBoxLayout(statusHeader);
    statusHeaderLayout->setContentsMargins(14, 10, 14, 10);
    statusHeaderLayout->setSpacing(10);

    axisLabel_ = new QLabel(statusHeader);
    axisLabel_->setObjectName("motionKeyLabel");
    axisCombo_ = new QComboBox(statusHeader);
    connect(axisCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &MotionPage::onAxisSelected);
    statusHeaderLayout->addWidget(axisLabel_);
    statusHeaderLayout->addWidget(axisCombo_, 1);
    statusCardLayout->addWidget(statusHeader);

    auto* statusBody = new QWidget(statusCard);
    statusBody->setObjectName("motionCardBody");
    auto* statusBodyLayout = new QVBoxLayout(statusBody);
    statusBodyLayout->setContentsMargins(16, 14, 16, 16);
    statusBodyLayout->setSpacing(12);

    // Hero Position box
    auto* posHero = new QFrame(statusBody);
    posHero->setObjectName("motionPosHero");
    auto* posHeroLayout = new QVBoxLayout(posHero);
    posHeroLayout->setContentsMargins(14, 12, 14, 12);
    posHeroLayout->setSpacing(4);
    auto* posCap = new QLabel(tr("Position (pulse)"), posHero);
    posCap->setObjectName("motionHeroCaption");
    posLabel_ = new QLabel("0.000", posHero);
    posLabel_->setObjectName("motionHeroValue");
    posHeroLayout->addWidget(posCap);
    posHeroLayout->addWidget(posLabel_);
    statusBodyLayout->addWidget(posHero);

    auto addTelemetryRow = [statusBodyLayout](QWidget* parent, const QString& caption, QLabel* valueLabel) {
        auto* row = new QHBoxLayout();
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);
        auto* cap = new QLabel(caption, parent);
        cap->setObjectName("motionKeyLabel");
        row->addWidget(cap);
        row->addStretch(1);
        row->addWidget(valueLabel);
        statusBodyLayout->addLayout(row);
        };

    nameLabel_ = new QLabel("--", statusBody);
    nameLabel_->setObjectName("motionValueLabel");
    targetLabel_ = new QLabel("--", statusBody);
    targetLabel_->setObjectName("motionValueLabel");
    servoLabel_ = new QLabel("--", statusBody);
    servoLabel_->setObjectName("motionBoolPill");
    movingLabel_ = new QLabel("--", statusBody);
    movingLabel_->setObjectName("motionBoolPill");

    addTelemetryRow(statusBody, tr("Selected Axis"), nameLabel_);
    statusBodyLayout->addWidget(makeMotionHairline(statusBody));
    addTelemetryRow(statusBody, tr("Target"), targetLabel_);
    statusBodyLayout->addWidget(makeMotionHairline(statusBody));
    addTelemetryRow(statusBody, tr("Servo"), servoLabel_);
    statusBodyLayout->addWidget(makeMotionHairline(statusBody));
    addTelemetryRow(statusBody, tr("Moving"), movingLabel_);

    statusBodyLayout->addStretch(1);
    statusCardLayout->addWidget(statusBody, 1);

    // --- Right Card: Axis Target, Jog & Commands ---
    auto* controlCard = new QFrame(this);
    controlCard->setObjectName("motionCard");
    auto* controlCardLayout = new QVBoxLayout(controlCard);
    controlCardLayout->setContentsMargins(1, 1, 1, 1);
    controlCardLayout->setSpacing(0);

    auto* controlHeader = new QFrame(controlCard);
    controlHeader->setObjectName("motionCardHeader");
    auto* controlHeaderLayout = new QHBoxLayout(controlHeader);
    controlHeaderLayout->setContentsMargins(16, 10, 16, 10);
    auto* controlTitle = new QLabel(tr("Target & Manual Jog"), controlHeader);
    controlTitle->setObjectName("motionCardTitle");
    controlHeaderLayout->addWidget(controlTitle);
    controlHeaderLayout->addStretch(1);
    controlCardLayout->addWidget(controlHeader);

    auto* controlBody = new QWidget(controlCard);
    controlBody->setObjectName("motionCardBody");
    auto* controlBodyLayout = new QVBoxLayout(controlBody);
    controlBodyLayout->setContentsMargins(16, 16, 16, 16);
    controlBodyLayout->setSpacing(10);

    auto makeAxisRow = [controlBody](QLabel*& labelOut, const QString& labelText,
        QDoubleSpinBox*& spinOut,
        QPushButton*& minusBtn, const QString& minusText,
        QPushButton*& plusBtn, const QString& plusText) {
            auto* rowFrame = new QFrame(controlBody);
            rowFrame->setObjectName("motionAxisRow");
            auto* rowLayout = new QHBoxLayout(rowFrame);
            rowLayout->setContentsMargins(12, 8, 12, 8);
            rowLayout->setSpacing(10);

            labelOut = new QLabel(labelText, rowFrame);
            labelOut->setObjectName("motionAxisLabel");
            labelOut->setMinimumWidth(90);

            spinOut = new QDoubleSpinBox(rowFrame);
            spinOut->setRange(-1e9, 1e9);
            spinOut->setDecimals(0);

            minusBtn = new QPushButton(minusText, rowFrame);
            minusBtn->setObjectName("jogButton");
            minusBtn->setCursor(Qt::PointingHandCursor);

            plusBtn = new QPushButton(plusText, rowFrame);
            plusBtn->setObjectName("jogButton");
            plusBtn->setCursor(Qt::PointingHandCursor);

            rowLayout->addWidget(labelOut);
            rowLayout->addWidget(spinOut, 1);
            rowLayout->addWidget(minusBtn);
            rowLayout->addWidget(plusBtn);
            return rowFrame;
        };

    controlBodyLayout->addWidget(makeAxisRow(tgtXLabel_, "X (pulse)", tgtXSpin_, jogXMinus_, "X-", jogXPlus_, "X+"));
    controlBodyLayout->addWidget(makeAxisRow(tgtYLabel_, "Y (pulse)", tgtYSpin_, jogYMinus_, "Y-", jogYPlus_, "Y+"));
    controlBodyLayout->addWidget(makeAxisRow(tgtZLabel_, "Z (pulse)", tgtZSpin_, jogZMinus_, "Z-", jogZPlus_, "Z+"));

    controlBodyLayout->addSpacing(4);
    controlBodyLayout->addWidget(makeMotionHairline(controlBody));
    controlBodyLayout->addSpacing(4);

    // Speed & Jog Step row
    auto* paramsGrid = new QGridLayout();
    paramsGrid->setContentsMargins(0, 0, 0, 0);
    paramsGrid->setHorizontalSpacing(14);
    paramsGrid->setVerticalSpacing(6);

    speedLabel_ = new QLabel(controlBody);
    speedLabel_->setObjectName("motionKeyLabel");
    speedSpin_ = new QDoubleSpinBox(controlBody);
    speedSpin_->setRange(1.0, 1e6);
    speedSpin_->setDecimals(0);
    speedSpin_->setValue(1000);

    jogStepLabel_ = new QLabel(tr("Jog step (pulse)"), controlBody);
    jogStepLabel_->setObjectName("motionKeyLabel");
    jogStepSpin_ = new QDoubleSpinBox(controlBody);
    jogStepSpin_->setRange(1.0, 1e7);
    jogStepSpin_->setDecimals(0);
    jogStepSpin_->setValue(100);

    paramsGrid->addWidget(speedLabel_, 0, 0);
    paramsGrid->addWidget(speedSpin_, 1, 0);
    paramsGrid->addWidget(jogStepLabel_, 0, 1);
    paramsGrid->addWidget(jogStepSpin_, 1, 1);
    controlBodyLayout->addLayout(paramsGrid);
    controlBodyLayout->addStretch(1);

    controlCardLayout->addWidget(controlBody, 1);

    // Footer Command Bar
    auto* footer = new QFrame(controlCard);
    footer->setObjectName("motionCardFooter");
    auto* btnRow = new QHBoxLayout(footer);
    btnRow->setContentsMargins(14, 12, 14, 12);
    btnRow->setSpacing(10);

    moveBtn_ = new QPushButton(footer);
    moveBtn_->setObjectName("motionMoveButton");
    moveBtn_->setCursor(Qt::PointingHandCursor);

    homeBtn_ = new QPushButton(footer);
    homeBtn_->setObjectName("motionHomeButton");
    homeBtn_->setCursor(Qt::PointingHandCursor);

    stopBtn_ = new QPushButton(footer);
    stopBtn_->setObjectName("motionStopButton");
    stopBtn_->setCursor(Qt::PointingHandCursor);

    estopBtn_ = new QPushButton(footer);
    estopBtn_->setObjectName("estopButton");
    estopBtn_->setCursor(Qt::PointingHandCursor);

    btnRow->addWidget(moveBtn_);
    btnRow->addWidget(homeBtn_);
    btnRow->addWidget(stopBtn_);
    btnRow->addStretch(1);
    btnRow->addWidget(estopBtn_);
    controlCardLayout->addWidget(footer);

    workspace->addWidget(statusCard, 2);
    workspace->addWidget(controlCard, 3);
    root->addLayout(workspace, 1);

    connect(moveBtn_, &QPushButton::clicked, this, &MotionPage::onMoveClicked);
    connect(homeBtn_, &QPushButton::clicked, this, &MotionPage::onHomeClicked);
    connect(stopBtn_, &QPushButton::clicked, this, &MotionPage::onStopClicked);
    connect(estopBtn_, &QPushButton::clicked, this, &MotionPage::onEstopClicked);
    connect(jogXPlus_, &QPushButton::clicked, this, [this] { onJogPlus(0); });
    connect(jogXMinus_, &QPushButton::clicked, this, [this] { onJogMinus(0); });
    connect(jogYPlus_, &QPushButton::clicked, this, [this] { onJogPlus(1); });
    connect(jogYMinus_, &QPushButton::clicked, this, [this] { onJogMinus(1); });
    connect(jogZPlus_, &QPushButton::clicked, this, [this] { onJogPlus(2); });
    connect(jogZMinus_, &QPushButton::clicked, this, [this] { onJogMinus(2); });
}

void MotionPage::retranslate() {
    auto& lm = LanguageManager::instance();
    if (titleLabel_) titleLabel_->setText(lm.text("motion.title"));
    axisLabel_->setText(lm.text("motion.axis"));
    tgtXLabel_->setText("X (pulse)");
    tgtYLabel_->setText("Y (pulse)");
    tgtZLabel_->setText("Z (pulse)");
    speedLabel_->setText(lm.text("motion.speed"));
    moveBtn_->setText(lm.text("motion.move"));
    homeBtn_->setText(lm.text("motion.home"));
    stopBtn_->setText(lm.text("motion.stop"));
    estopBtn_->setText(lm.text("motion.estop"));
}

void MotionPage::refreshAxes() {
    axisCombo_->clear();
    const auto& ms = MotionService::instance();
    for (const auto& a : ms.axes()) {
        axisCombo_->addItem(a.name, a.id);
    }
    if (!ms.axes().isEmpty()) {
        currentAxisId_ = ms.axes().first().id;
        onAxisSelected(0);
    }
    else {
        currentAxisId_ = -1;
        nameLabel_->setText("--");
        posLabel_->setText("--");
        targetLabel_->setText("--");
        servoLabel_->setText("--");
        movingLabel_->setText("--");
    }
    refreshStatus();
}

void MotionPage::refreshStatus() {
    const auto& ms = MotionService::instance();
    QString stateText;
    QString stateKey;
    switch (ms.state()) {
    case MotionService::State::Disconnected:
        stateText = "Disconnected";
        stateKey = "disconnected";
        break;
    case MotionService::State::Idle:
        stateText = "Idle";
        stateKey = "idle";
        break;
    case MotionService::State::Moving:
        stateText = "Moving";
        stateKey = "moving";
        break;
    case MotionService::State::Error:
        stateText = "Error";
        stateKey = "error";
        break;
    }
    statusLabel_->setText(QString("Backend: %1").arg(stateText));
    statusLabel_->setProperty("state", stateKey);
    statusLabel_->style()->unpolish(statusLabel_);
    statusLabel_->style()->polish(statusLabel_);
}

void MotionPage::onAxisSelected(int index) {
    if (index < 0 || index >= MotionService::instance().axes().size()) return;
    const auto& a = MotionService::instance().axes().at(index);
    currentAxisId_ = a.id;
    nameLabel_->setText(a.name);
    posLabel_->setText(QString::number(a.position, 'f', 3));
    targetLabel_->setText(QString::number(a.targetPos, 'f', 3));

    servoLabel_->setText(a.servoOn ? "ON" : "OFF");
    servoLabel_->setProperty("active", a.servoOn);
    servoLabel_->style()->unpolish(servoLabel_);
    servoLabel_->style()->polish(servoLabel_);

    movingLabel_->setText(a.moving ? "YES" : "NO");
    movingLabel_->setProperty("active", a.moving);
    movingLabel_->style()->unpolish(movingLabel_);
    movingLabel_->style()->polish(movingLabel_);
}

void MotionPage::onPositionChanged(int axis, double pos) {
    if (axis != currentAxisId_) return;
    posLabel_->setText(QString::number(pos, 'f', 3));
}

void MotionPage::onMotionStateChanged(MotionService::State) {
    refreshStatus();
    if (axisCombo_ && axisCombo_->currentIndex() >= 0) {
        onAxisSelected(axisCombo_->currentIndex());
    }
}

void MotionPage::onMoveClicked() {
    if (currentAxisId_ < 0) return;
    auto& ms = MotionService::instance();
    const double speed = speedSpin_->value();
    const int axisOffset = currentAxisId_;

    double targetPos = 0.0;
    if (axisOffset == 0) targetPos = tgtXSpin_->value();
    else if (axisOffset == 1) targetPos = tgtYSpin_->value();
    else if (axisOffset == 2) targetPos = tgtZSpin_->value();
    else return;

    ms.moveAbsolute(axisOffset, targetPos, speed);
    AppLogger::instance().info(QString("Motion: move axis=%1 pos=%2 speed=%3")
        .arg(currentAxisId_).arg(targetPos).arg(speed));
}

void MotionPage::onHomeClicked() {
    if (currentAxisId_ < 0) return;
    MotionService::instance().home(currentAxisId_);
}

void MotionPage::onStopClicked() {
    if (currentAxisId_ < 0) return;
    MotionService::instance().stopMove(currentAxisId_);
}

void MotionPage::onEstopClicked() {
    auto& ms = MotionService::instance();
    for (const auto& a : ms.axes()) ms.emergencyStop(a.id);
}

void MotionPage::onJogPlus(int axis) {
    if (axis >= MotionService::instance().axes().size()) return;
    const int axisId = MotionService::instance().axes().at(axis).id;
    MotionService::instance().moveRelative(axisId, jogStepSpin_->value(), speedSpin_->value());
}

void MotionPage::onJogMinus(int axis) {
    if (axis >= MotionService::instance().axes().size()) return;
    const int axisId = MotionService::instance().axes().at(axis).id;
    MotionService::instance().moveRelative(axisId, -jogStepSpin_->value(), speedSpin_->value());
}