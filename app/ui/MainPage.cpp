#include "MainPage.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QStyle>
#include <QVBoxLayout>

#include "FrameThread.h"
#include "LanguageManager.h"

MainPage::MainPage(QWidget* parent)
    : QFrame(parent) {
    setObjectName("pageFrame");
    setProperty("role", "main");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->setContentsMargins(16, 14, 16, 14);

    // (1) Live camera viewport wrapped in a clean bordered card
    auto* previewCard = new QFrame(this);
    previewCard->setObjectName("mainPreviewCard");
    auto* previewLayout = new QVBoxLayout(previewCard);
    previewLayout->setContentsMargins(4, 4, 4, 4);
    previewLayout->setSpacing(0);

    view_ = new FrameView(previewCard);
    previewLayout->addWidget(view_);
    layout->addWidget(previewCard, 1);

    // (2) Inspection status banner + high-contrast OK/NG count pills
    resultBanner_ = new QFrame(this);
    resultBanner_->setObjectName("resultBanner");
    resultBanner_->setFixedHeight(76);

    auto* bannerLayout = new QHBoxLayout(resultBanner_);
    bannerLayout->setContentsMargins(16, 10, 16, 10);
    bannerLayout->setSpacing(12);

    auto* okPill = new QFrame(resultBanner_);
    okPill->setObjectName("bannerCountPill");
    auto* okPillLayout = new QHBoxLayout(okPill);
    okPillLayout->setContentsMargins(12, 4, 12, 4);
    okPillLayout->setSpacing(8);
    auto* okCap = new QLabel(okPill);
    okCap->setObjectName("bannerOkCaption");
    okCountLabel_ = new QLabel("0", okPill);
    okCountLabel_->setObjectName("countLabel");
    okCountLabel_->setProperty("state", "ok");
    okPillLayout->addWidget(okCap);
    okPillLayout->addWidget(okCountLabel_);

    auto* ngPill = new QFrame(resultBanner_);
    ngPill->setObjectName("bannerCountPill");
    auto* ngPillLayout = new QHBoxLayout(ngPill);
    ngPillLayout->setContentsMargins(12, 4, 12, 4);
    ngPillLayout->setSpacing(8);
    auto* ngCap = new QLabel(ngPill);
    ngCap->setObjectName("bannerNgCaption");
    ngCountLabel_ = new QLabel("0", ngPill);
    ngCountLabel_->setObjectName("countLabel");
    ngCountLabel_->setProperty("state", "ng");
    ngPillLayout->addWidget(ngCap);
    ngPillLayout->addWidget(ngCountLabel_);

    bannerLayout->addWidget(okPill);
    bannerLayout->addWidget(ngPill);

    resultStateLabel_ = new QLabel("IDLE", resultBanner_);
    resultStateLabel_->setObjectName("resultState");
    resultStateLabel_->setAlignment(Qt::AlignCenter);
    resultStateLabel_->setMinimumWidth(220);
    bannerLayout->addWidget(resultStateLabel_, 1);

    layout->addWidget(resultBanner_);

    // (3) Action dock bar
    auto* actionBar = new QFrame(this);
    actionBar->setObjectName("mainActionBar");
    auto* buttonLayout = new QHBoxLayout(actionBar);
    buttonLayout->setSpacing(12);
    buttonLayout->setContentsMargins(14, 10, 14, 10);

    startButton_ = new QPushButton(actionBar);
    startButton_->setObjectName("startButton");
    startButton_->setCursor(Qt::PointingHandCursor);
    stopButton_ = new QPushButton(actionBar);
    stopButton_->setObjectName("stopButton");
    stopButton_->setCursor(Qt::PointingHandCursor);
    triggerButton_ = new QPushButton(actionBar);
    triggerButton_->setObjectName("triggerButton");
    triggerButton_->setCursor(Qt::PointingHandCursor);
    captureButton_ = new QPushButton(actionBar);
    captureButton_->setObjectName("captureButton");
    captureButton_->setCursor(Qt::PointingHandCursor);

    buttonLayout->addWidget(startButton_);
    buttonLayout->addWidget(stopButton_);
    buttonLayout->addWidget(triggerButton_);
    buttonLayout->addStretch(1);
    buttonLayout->addWidget(captureButton_);

    layout->addWidget(actionBar);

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

void MainPage::setPreviewError(const QString& text) {
    view_->setErrorText(text);
}

void MainPage::setOverlays(const QVector<FrameView::Overlay>& overlays) {
    view_->setOverlays(overlays);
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

    if (auto* okCap = findChild<QLabel*>(QStringLiteral("bannerOkCaption"))) {
        okCap->setText(lm.text("panel.ok_count"));
    }
    if (auto* ngCap = findChild<QLabel*>(QStringLiteral("bannerNgCaption"))) {
        ngCap->setText(lm.text("panel.ng_count"));
    }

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