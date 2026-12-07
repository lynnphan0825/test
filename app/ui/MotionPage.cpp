#include "MotionPage.h"

#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "AppLogger.h"
#include "LanguageManager.h"

MotionPage::MotionPage(QWidget* parent) : QFrame(parent) {
    setObjectName("pageFrame");
    setupUi();
    retranslate();

    auto& ms = MotionService::instance();
    connect(&ms, &MotionService::axesChanged, this, &MotionPage::refreshAxes);
    connect(&ms, &MotionService::positionChanged, this, &MotionPage::onPositionChanged);
    connect(&ms, &MotionService::stateChanged, this, &MotionPage::onMotionStateChanged);

    if (!ms.initialize()) {
        statusLabel_->setText(tr("Motion backend not available"));
        errorLabel_->setText(ms.lastError().isEmpty()
            ? tr("Unknown error - check Diagnostics tab for logs")
            : ms.lastError());
        errorLabel_->setVisible(true);
    } else {
        errorLabel_->setVisible(false);
    }
    refreshAxes();
    refreshStatus();
}

void MotionPage::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setSpacing(16);
    root->setContentsMargins(24, 24, 24, 24);

    auto* title = new QLabel(this);
    title->setObjectName("sectionLabel");
    root->addWidget(title);

    auto* statusRow = new QHBoxLayout();
    statusLabel_ = new QLabel(this);
    statusLabel_->setObjectName("valueLabel");
    statusRow->addWidget(statusLabel_);
    statusRow->addStretch();
    root->addLayout(statusRow);

    errorLabel_ = new QLabel(this);
    errorLabel_->setObjectName("errorLabel");
    errorLabel_->setStyleSheet("color: #f55; font-weight: bold;");
    errorLabel_->setWordWrap(true);
    errorLabel_->setVisible(false);
    root->addWidget(errorLabel_);

    auto* form = new QFormLayout();
    form->setSpacing(8);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    axisLabel_  = new QLabel(this);
    axisCombo_  = new QComboBox(this);
    connect(axisCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MotionPage::onAxisSelected);
    form->addRow(axisLabel_, axisCombo_);

    nameLabel_  = new QLabel("--", this);
    form->addRow(new QLabel(""), nameLabel_);
    posLabel_   = new QLabel("0.000", this);
    posLabel_->setObjectName("valueLabel");
    form->addRow(new QLabel("Position"), posLabel_);
    targetLabel_ = new QLabel("--", this);
    form->addRow(new QLabel("Target"), targetLabel_);
    servoLabel_ = new QLabel("--", this);
    form->addRow(new QLabel("Servo"), servoLabel_);
    movingLabel_ = new QLabel("--", this);
    form->addRow(new QLabel("Moving"), movingLabel_);

    root->addLayout(form);

    auto* posGroup = new QGridLayout();
    posGroup->setSpacing(8);

    tgtXLabel_ = new QLabel("X (pulse)", this);
    tgtXSpin_  = new QDoubleSpinBox(this);
    tgtXSpin_->setRange(-1e9, 1e9);
    tgtXSpin_->setDecimals(0);
    posGroup->addWidget(tgtXLabel_, 0, 0);
    posGroup->addWidget(tgtXSpin_,  0, 1);

    tgtYLabel_ = new QLabel("Y (pulse)", this);
    tgtYSpin_  = new QDoubleSpinBox(this);
    tgtYSpin_->setRange(-1e9, 1e9);
    tgtYSpin_->setDecimals(0);
    posGroup->addWidget(tgtYLabel_, 1, 0);
    posGroup->addWidget(tgtYSpin_,  1, 1);

    tgtZLabel_ = new QLabel("Z (pulse)", this);
    tgtZSpin_  = new QDoubleSpinBox(this);
    tgtZSpin_->setRange(-1e9, 1e9);
    tgtZSpin_->setDecimals(0);
    posGroup->addWidget(tgtZLabel_, 2, 0);
    posGroup->addWidget(tgtZSpin_,  2, 1);

    speedLabel_ = new QLabel("Speed (pps)", this);
    speedSpin_  = new QDoubleSpinBox(this);
    speedSpin_->setRange(1.0, 1e6);
    speedSpin_->setDecimals(0);
    speedSpin_->setValue(1000);
    posGroup->addWidget(speedLabel_, 3, 0);
    posGroup->addWidget(speedSpin_,  3, 1);

    root->addLayout(posGroup);

    auto* jogRow = new QHBoxLayout();
    jogRow->setSpacing(8);
    jogXPlus_   = new QPushButton("X+", this);
    jogXMinus_  = new QPushButton("X-", this);
    jogYPlus_   = new QPushButton("Y+", this);
    jogYMinus_  = new QPushButton("Y-", this);
    jogZPlus_   = new QPushButton("Z+", this);
    jogZMinus_  = new QPushButton("Z-", this);
    jogRow->addWidget(jogXPlus_);
    jogRow->addWidget(jogXMinus_);
    jogRow->addStretch();
    jogRow->addWidget(jogYPlus_);
    jogRow->addWidget(jogYMinus_);
    jogRow->addStretch();
    jogRow->addWidget(jogZPlus_);
    jogRow->addWidget(jogZMinus_);
    root->addLayout(jogRow);

    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(12);
    moveBtn_   = new QPushButton(this);
    moveBtn_->setMinimumHeight(40);
    homeBtn_   = new QPushButton(this);
    homeBtn_->setMinimumHeight(40);
    stopBtn_   = new QPushButton(this);
    stopBtn_->setMinimumHeight(40);
    estopBtn_  = new QPushButton(this);
    estopBtn_->setObjectName("estopButton");
    estopBtn_->setMinimumHeight(40);
    btnRow->addWidget(moveBtn_);
    btnRow->addWidget(homeBtn_);
    btnRow->addWidget(stopBtn_);
    btnRow->addWidget(estopBtn_);
    root->addLayout(btnRow);

    connect(moveBtn_,   &QPushButton::clicked, this, &MotionPage::onMoveClicked);
    connect(homeBtn_,   &QPushButton::clicked, this, &MotionPage::onHomeClicked);
    connect(stopBtn_,   &QPushButton::clicked, this, &MotionPage::onStopClicked);
    connect(estopBtn_,  &QPushButton::clicked, this, &MotionPage::onEstopClicked);
    connect(jogXPlus_,  &QPushButton::clicked, this, [this]{ onJogPlus(0); });
    connect(jogXMinus_, &QPushButton::clicked, this, [this]{ onJogMinus(0); });
    connect(jogYPlus_,  &QPushButton::clicked, this, [this]{ onJogPlus(1); });
    connect(jogYMinus_, &QPushButton::clicked, this, [this]{ onJogMinus(1); });
    connect(jogZPlus_,  &QPushButton::clicked, this, [this]{ onJogPlus(2); });
    connect(jogZMinus_, &QPushButton::clicked, this, [this]{ onJogMinus(2); });

    root->addStretch();
}

void MotionPage::retranslate() {
    auto& lm = LanguageManager::instance();
    auto* t = qobject_cast<QLabel*>(this->findChild<QLabel*>("sectionLabel"));
    if (t) t->setText(lm.text("motion.title"));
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
    } else {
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
    switch (ms.state()) {
        case MotionService::State::Disconnected: stateText = "Disconnected"; break;
        case MotionService::State::Idle:         stateText = "Idle"; break;
        case MotionService::State::Moving:       stateText = "Moving"; break;
        case MotionService::State::Error:        stateText = "Error"; break;
    }
    statusLabel_->setText(QString("Backend: %1").arg(stateText));
}

void MotionPage::onAxisSelected(int index) {
    if (index < 0 || index >= MotionService::instance().axes().size()) return;
    const auto& a = MotionService::instance().axes().at(index);
    currentAxisId_ = a.id;
    nameLabel_->setText(a.name);
    posLabel_->setText(QString::number(a.position, 'f', 3));
    targetLabel_->setText(QString::number(a.targetPos, 'f', 3));
    servoLabel_->setText(a.servoOn ? "ON" : "OFF");
    movingLabel_->setText(a.moving ? "YES" : "NO");
}

void MotionPage::onPositionChanged(int axis, double pos) {
    if (axis != currentAxisId_) return;
    posLabel_->setText(QString::number(pos, 'f', 3));
}

void MotionPage::onMotionStateChanged(MotionService::State) {
    refreshStatus();
}

void MotionPage::onMoveClicked() {
    if (currentAxisId_ < 0) return;
    auto& ms = MotionService::instance();
    const double speed = speedSpin_->value();
    const int axisOffset = currentAxisId_;
    const double tgtX = tgtXSpin_->value();
    const double tgtY = tgtYSpin_->value();
    const double tgtZ = tgtZSpin_->value();
    if (axisOffset == 0) ms.moveAbsolute(axisOffset, tgtX, speed);
    if (axisOffset == 1) ms.moveAbsolute(axisOffset, tgtY, speed);
    if (axisOffset == 2) ms.moveAbsolute(axisOffset, tgtZ, speed);
    AppLogger::instance().info(QString("Motion: move axis=%1 pos=%2 speed=%3")
        .arg(currentAxisId_).arg(tgtX).arg(speed));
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
    MotionService::instance().moveRelative(axisId, 100, speedSpin_->value());
}

void MotionPage::onJogMinus(int axis) {
    if (axis >= MotionService::instance().axes().size()) return;
    const int axisId = MotionService::instance().axes().at(axis).id;
    MotionService::instance().moveRelative(axisId, -100, speedSpin_->value());
}
