#include "MainPage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStyle>

#include "FrameThread.h"
#include "LanguageManager.h"

MainPage::MainPage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 0);

    view_ = new FrameView(this);
    layout->addWidget(view_, 1);

    resultBanner_ = new QFrame(this);
    resultBanner_->setObjectName("resultBanner");
    resultBanner_->setFixedHeight(110);

    auto* bannerLayout = new QHBoxLayout(resultBanner_);
    bannerLayout->setContentsMargins(24, 16, 24, 16);
    bannerLayout->setSpacing(24);

    auto* countLayout = new QVBoxLayout();
    countLayout->setSpacing(4);
    okCountLabel_ = new QLabel("0", this);
    okCountLabel_->setObjectName("countLabel");
    okCountLabel_->setProperty("state", "ok");
    okCountLabel_->setMinimumWidth(80);
    ngCountLabel_ = new QLabel("0", this);
    ngCountLabel_->setObjectName("countLabel");
    ngCountLabel_->setProperty("state", "ng");
    ngCountLabel_->setMinimumWidth(80);
    countLayout->addWidget(okCountLabel_);
    countLayout->addWidget(ngCountLabel_);
    bannerLayout->addLayout(countLayout);

    resultStateLabel_ = new QLabel("IDLE", this);
    resultStateLabel_->setObjectName("resultState");
    resultStateLabel_->setAlignment(Qt::AlignCenter);
    resultStateLabel_->setMinimumWidth(280);
    bannerLayout->addWidget(resultStateLabel_, 1);

    layout->addWidget(resultBanner_);

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(16);
    buttonLayout->setContentsMargins(24, 16, 24, 16);

    startButton_ = new QPushButton(this);
    startButton_->setObjectName("startButton");
    stopButton_ = new QPushButton(this);
    stopButton_->setObjectName("stopButton");
    triggerButton_ = new QPushButton(this);
    triggerButton_->setObjectName("triggerButton");
    captureButton_ = new QPushButton(this);
    captureButton_->setObjectName("captureButton");
    captureButton_->setMinimumWidth(140);
    captureButton_->setMinimumHeight(40);

    buttonLayout->addWidget(startButton_);
    buttonLayout->addWidget(stopButton_);
    buttonLayout->addWidget(triggerButton_);
    buttonLayout->addStretch();
    buttonLayout->addWidget(captureButton_);

    layout->addLayout(buttonLayout);

    connect(startButton_, &QPushButton::clicked, this, &MainPage::startRequested);
    connect(stopButton_, &QPushButton::clicked, this, &MainPage::stopRequested);
    connect(triggerButton_, &QPushButton::clicked, this, &MainPage::triggerRequested);
    connect(captureButton_, &QPushButton::clicked, this, &MainPage::captureRequested);

    retranslate();
    setResultState(ResultState::Idle);
}

MainPage::~MainPage() = default;

void MainPage::setFrameThread(FrameThread* thread) { thread_ = thread; }

void MainPage::setResultState(ResultState state) {
    currentState_ = state;
    updateResultBanner();
}

void MainPage::setOkCount(int count) {
    okCount_ = count;
    okCountLabel_->setText(QString::number(count));
}

void MainPage::setNgCount(int count) {
    ngCount_ = count;
    ngCountLabel_->setText(QString::number(count));
}

void MainPage::setPreviewImage(const QImage& image) {
    view_->setImage(image);
}

void MainPage::setPreviewState(FrameView::State state) {
    view_->setState(state);
}

void MainPage::setHint(const QString& text) {
    view_->setHint(text);
}

void MainPagcf512587a42bab009e24094b47319dc142112b52c2664268f4ee6b2ea0d22274setPreviewError(const QString& text) {
    view_->setErrorText(text);
}

void MainPage::setProdMode(bool isProd) {
    auto& lm = LanguageManager::instance();
    startButton_->setEnabled(isProd);
    stopButton_->setEnabled(isProd);
    startButton_->setToolTip(isProd ? QString() : lm.text("tooltip.prod_only"));
    stopButton_->setToolTip(isProd ? QString() : lm.text("tooltip.prod_only"));
}

void MainPage::retranslate() {
    auto& lm = LanguageManager::instance();
    startButton_->setText(lm.text("action.start"));
    stopButton_->setText(lm.text("action.stop"));
    triggerButton_->setText(lm.text("action.trigger"));
    captureButton_->setText(lm.text("action.capture"));
    updateResultBanner();
}

void MainPage::updateResultBanner() {
    auto& lm = LanguageManager::instance();
    resultStateLabel_->setText(lm.text(resultStateKey(currentState_)));

    const QString stateName = resultStateKey(currentState_).replace("result.", "");
    resultBanner_->setProperty("state", stateName);
    resultBanner_->style()->unpolish(resultBanner_);
    resultBanner_->style()->polish(resultBanner_);
}

QString MainPage::resultStateKey(ResultState state) const {
    switch (state) {
    case ResultState::Idle:
        return "result.idle";
    case ResultState::Ready:
        return "result.ready";
    case ResultState::Capturing:
        return "result.capturing";
    case ResultState::Processing:
        return "result.processing";
    case ResultState::Pass:
        return "result.pass";
    case ResultState::Fail:
        return "result.fail";
    }
    return "result.idle";
}
