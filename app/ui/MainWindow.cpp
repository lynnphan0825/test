#include "MainWindow.h"
#include "widgets/Toast.h"
#include "AuthService.h"
#include "SessionManager.h"
#include "MesClient.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QStatusBar>
#include <QStyle>
#include <QToolBar>
#include <QtConcurrent/QtConcurrent>

#include "AppLogger.h"
#include "AppSettingsStore.h"
#include "BoundedPage.h"
#include "CameraSettingsStore.h"
#include "DiagnosticsPage.h"
#include "FrameThread.h"
#include "InfoPanel.h"
#include "InkCalibrationLog.h"
#include "InspectionRunner.h"
#include "LanguageManager.h"
#include "MainPage.h"
#include "ModeManager.h"
#include "MotionPage.h"
#include "OeeCounter.h"
#include "ProductData.h"
#include "Recipe.h"
#include "SettingsPage.h"

namespace {

    QFrame* makeStatusDivider(QWidget* parent) {
        auto* line = new QFrame(parent);
        line->setObjectName("statusDivider");
        line->setFixedSize(1, 14);
        return line;
    }

    InkCalibrationRow buildInkCalibrationRow(const InspectionResult& result) {
        InkCalibrationRow row;
        row.timestamp = QDateTime::currentDateTime().toString(
            QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
        if (!result.valid) {
            row.verdict = QStringLiteral("INVALID");
            row.errors << (result.error.isEmpty() ? QStringLiteral("inspection invalid")
                                                  : result.error);
            return row;
        }
        row.verdict = result.overallPass ? QStringLiteral("PASS") : QStringLiteral("NG");
        for (const auto& r : result.rois) {
            if (r.name == QLatin1String("textBlock")) {
                row.textBlockInkRatio = r.inkRatio;
            }
            else if (r.name == QLatin1String("serialId")) {
                row.serial = r.text.trimmed();
                row.serialInkRatio = r.inkRatio;
                row.serialInkWidth = r.inkWidth;
            }
            if (!r.error.isEmpty()) {
                row.errors << QStringLiteral("%1: %2").arg(r.name, r.error);
            }
            else if (!r.pass) {
                row.errors << QStringLiteral("%1: failed").arg(r.name);
            }
        }
        return row;
    }

}  // namespace

MainWindow::MainWindow(aoi::CameraConfig cfg, QWidget* parent)
    : QMainWindow(parent), cfg_(std::move(cfg)) {
    setWindowTitle("Parrot AOI V2");
    setMinimumSize(1280, 800);
    resize(1440, 900);

    productData_ = new ProductData();

    setupUi();
    setupToolBar();
    setupCentralWidget();
    setupStatusBar();
    connectSignals();
    initMes();

    // app_settings.json: capturing delay between Trigger and frame capture.
    {
        AppSettings settings;
        QString appCfgErr;
        const QString path = findAppSettingsFile();
        if (path.isEmpty()) {
            AppLogger::instance().info(
                QStringLiteral("[Config] app_settings.json not found; using defaults (capturingDelayMs=%1)")
                .arg(settings.capturingDelayMs));
        }
        else if (loadAppSettings(path, settings, &appCfgErr)) {
            AppLogger::instance().info(
                QStringLiteral("[Config] app settings loaded from %1 (capturingDelayMs=%2)")
                .arg(path).arg(settings.capturingDelayMs));
        }
        else {
            AppLogger::instance().warn(
                QStringLiteral("[Config] app_settings.json invalid (%1); using defaults (capturingDelayMs=%2)")
                .arg(appCfgErr).arg(settings.capturingDelayMs));
        }
        InspectionRunner::instance().setCapturingDelayMs(settings.capturingDelayMs);
    }

    thread_ = new FrameThread(cfg_, this);
    connect(thread_, &FrameThread::frameReady, this, &MainWindow::onFrame);
    connect(thread_, &FrameThread::failed, this, &MainWindow::onFailed);
    connect(thread_, &FrameThread::connected, this, &MainWindow::onCameraConnected);
    thread_->start();

    mainPage_->setFrameThread(thread_);
    connect(mainPage_, &MainPage::captureRequested, this, &MainWindow::onCaptureRequested);

    clockTimer_ = new QTimer(this);
    connect(clockTimer_, &QTimer::timeout, this, &MainWindow::updateClock);
    clockTimer_->start(1000);
    updateClock();

    fpsTimer_ = new QTimer(this);
    connect(fpsTimer_, &QTimer::timeout, this, &MainWindow::updateFps);
    fpsTimer_->start(1000);

    auto& lm = LanguageManager::instance();
    applyRoleToUi();
    refreshSessionDisplay();

#ifdef AOI_MOCK_MODE
    Toast::showMessage(this, lm.text("toastMockActive"), Toast::Severity::Warning, 5000);
#endif
    connect(&lm, &LanguageManager::languageChanged, this, &MainWindow::onLanguageChanged);

    if (logoutButton_) {
        connect(logoutButton_, &QPushButton::clicked,
            this, &MainWindow::onLogoutClicked);
    }

    auto& sm = SessionManager::instance();
    connect(&sm, &SessionManager::loggedOut, this, [this]() {
        refreshSessionDisplay();
        close();
        });

    auto& mm = ModeManager::instance();
    connect(&mm, &ModeManager::modeChanged, this, [this](AppMode) {
        firstFrameShown_ = false;
        previewFrozen_ = true;
        applyModeToUi();
        });

    auto& runner = InspectionRunner::instance();
    connect(&runner, &InspectionRunner::stateChanged, this,
        [this](InspectionState s) { onInspectionStateChanged(static_cast<int>(s)); });
    connect(&runner, &InspectionRunner::cycleTimeChanged, this,
        [this](int lastMs, double averageMs, int samples) {
            infoPanel_->setCycleTimeMs(lastMs, averageMs, samples);
        });
    connect(&runner, &InspectionRunner::inspectionCompleted, this,
        &MainWindow::onInspectionCompleted);

    auto& oee = OeeCounter::instance();
    connect(&oee, &OeeCounter::countersChanged, this, &MainWindow::onCountersChanged);

    auto& log = AppLogger::instance();
    connect(&log, &AppLogger::entryAdded, this,
        [this](const AppLogger::Entry& e) { onLogEntryAdded(e.level, e.message); });

    setUserRole(UserRole::Operator);
    applyModeToUi();
    refreshCounters();
    stackedWidget_->setCurrentIndex(0);

    AppLogger::instance().info("AoiSystem MVP started");
    AppLogger::instance().info(QString("mode=Dev camera.source=%1 path=%2")
        .arg(QString::fromStdString(cfg_.source))
        .arg(QString::fromStdString(cfg_.filePattern)));
    AppLogger::instance().info(QString("log file: %1")
        .arg(AppLogger::instance().logFilePath()));
    AppLogger::instance().info("Send logs/<today>.log back to developer to diagnose issues");
}

MainWindow::~MainWindow() {
    if (thread_) {
        thread_->requestStop();
        thread_->wait();
    }
}

void MainWindow::setupUi() { setAutoFillBackground(false); }

void MainWindow::setupToolBar() {
    toolBar_ = addToolBar("Navigation");
    toolBar_->setObjectName("mainNavBar");
    toolBar_->setMovable(false);
    toolBar_->setIconSize({ 16, 16 });
    toolBar_->setToolButtonStyle(Qt::ToolButtonTextOnly);

    navGroup_ = new QActionGroup(this);
    navGroup_->setExclusive(true);

    auto& lm = LanguageManager::instance();

    mainAction_ = new QAction(lm.text("nav.main"), this);
    mainAction_->setCheckable(true); mainAction_->setData(0);
    motionAction_ = new QAction(lm.text("nav.motion"), this);
    motionAction_->setCheckable(true); motionAction_->setData(2);
    diagnosticsAction_ = new QAction(lm.text("nav.diagnostics"), this);
    diagnosticsAction_->setCheckable(true); diagnosticsAction_->setData(3);
    boundedAction_ = new QAction(lm.text("nav.bounded"), this);
    boundedAction_->setCheckable(true); boundedAction_->setData(4);
    settingsAction_ = new QAction(lm.text("nav.settings"), this);
    settingsAction_->setCheckable(true); settingsAction_->setData(1);

    navGroup_->addAction(mainAction_);
    navGroup_->addAction(settingsAction_);
    navGroup_->addAction(motionAction_);
    navGroup_->addAction(diagnosticsAction_);
    navGroup_->addAction(boundedAction_);

    toolBar_->addAction(mainAction_);
    toolBar_->addAction(settingsAction_);
    toolBar_->addAction(motionAction_);
    toolBar_->addAction(diagnosticsAction_);
    toolBar_->addAction(boundedAction_);

    for (QAction* act : navGroup_->actions()) {
        if (auto* btn = toolBar_->widgetForAction(act)) {
            btn->setCursor(Qt::PointingHandCursor);
        }
    }

    mainAction_->setChecked(true);

    toolBar_->addSeparator();

    importAction_ = new QAction(lm.text("action.import"), this);
    toolBar_->addAction(importAction_);
    if (auto* btn = toolBar_->widgetForAction(importAction_)) {
        btn->setObjectName("importToolButton");
        btn->setCursor(Qt::PointingHandCursor);
    }

    modeAction_ = new QAction(this);
    modeAction_->setCheckable(true);
    toolBar_->addAction(modeAction_);
    if (auto* btn = toolBar_->widgetForAction(modeAction_)) {
        btn->setObjectName("modeToggleButton");
        btn->setCursor(Qt::PointingHandCursor);
    }

    auto* spacer = new QWidget(this);
    spacer->setObjectName("toolbarSpacer");
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolBar_->addWidget(spacer);

    roleCombo_ = new QComboBox(this);
    roleCombo_->addItem(lm.text("role.operator"), static_cast<int>(UserRole::Operator));
    roleCombo_->addItem(lm.text("role.engineer"), static_cast<int>(UserRole::Engineer));
    roleCombo_->setCurrentIndex(0);
    roleCombo_->setMinimumWidth(108);
    toolBar_->addWidget(roleCombo_);

    languageCombo_ = new QComboBox(this);
    languageCombo_->addItem(lm.text("lang.en"), static_cast<int>(Language::English));
    languageCombo_->addItem(lm.text("lang.vi"), static_cast<int>(Language::Vietnamese));
    languageCombo_->addItem(lm.text("lang.zh"), static_cast<int>(Language::Chinese));
    languageCombo_->setCurrentIndex(0);
    languageCombo_->setMinimumWidth(108);
    toolBar_->addWidget(languageCombo_);
}

void MainWindow::setupCentralWidget() {
    centralWidget_ = new QWidget(this);
    setCentralWidget(centralWidget_);

    auto* layout = new QHBoxLayout(centralWidget_);
    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 0);

    infoPanel_ = new InfoPanel(this);
    {
        QString err;
        const QStringList products = Recipe::listAvailableProducts(&err);
        if (products.isEmpty()) {
            AppLogger::instance().warn(QString("Product type combo empty: %1").arg(err));
        }
        const QString selected = products.isEmpty() ? QString() : products.first();
        infoPanel_->setProductTypes(products, selected);
        currentProductType_ = selected;
    }
    layout->addWidget(infoPanel_);

    stackedWidget_ = new QStackedWidget(this);
    layout->addWidget(stackedWidget_, 1);

    mainPage_ = new MainPage(this);
    settingsPage_ = new SettingsPage(this);
    motionPage_ = new MotionPage(this);
    diagnosticsPage_ = new DiagnosticsPage(this);
    boundedPage_ = new BoundedPage(this);

    stackedWidget_->addWidget(mainPage_);
    stackedWidget_->addWidget(settingsPage_);
    stackedWidget_->addWidget(motionPage_);
    stackedWidget_->addWidget(diagnosticsPage_);
    stackedWidget_->addWidget(boundedPage_);

    const QString res = QString::number(cfg_.width > 0 ? cfg_.width : 5472) + " x " +
        QString::number(cfg_.height > 0 ? cfg_.height : 3648);

    diagnosticsPage_->setCameraSource(QString::fromStdString(cfg_.source));
    diagnosticsPage_->setResolution(res);

    settingsPage_->setConnectionType(QString::fromStdString(cfg_.source));
    settingsPage_->setCameraIp(QString::fromStdString(cfg_.ip));
    settingsPage_->setGigePacketSize(cfg_.gigePacketSize);
    settingsPage_->setExposure(static_cast<int>(cfg_.exposureUs));
    settingsPage_->setGain(cfg_.gainDb);
    settingsPage_->setBlackLevel(cfg_.blackLevel);
    settingsPage_->setFrameRate(cfg_.frameRateFps);
    settingsPage_->setAutoWhiteBalanceOnce(cfg_.autoWhiteBalanceOnce);
    settingsPage_->setCropMode(cfg_.cropMode);
    settingsPage_->setCropPct(cfg_.cropPct);

    connect(settingsPage_, &SettingsPage::applyRequested, this,
        [this](const QString& type, const QString&, const QString& ip,
            int exposureUs, double gainDb, int blackLevel, double frameRateFps,
            int cropMode, int cropPct, bool autoWhiteBalanceOnce, int gigePacketSize) {
                cfg_.source = type.toStdString();
                cfg_.ip = ip.toStdString();
                cfg_.exposureUs = exposureUs;
                cfg_.gigePacketSize = gigePacketSize;
                cfg_.autoWhiteBalanceOnce = autoWhiteBalanceOnce;
                cfg_.gainDb = static_cast<float>(gainDb);
                cfg_.blackLevel = blackLevel;
                cfg_.frameRateFps = static_cast<float>(frameRateFps);
                cfg_.frameRateEnabled = frameRateFps > 0.0f;
                cfg_.cropMode = cropMode;
                cfg_.cropPct = cropPct;

                diagnosticsPage_->setCameraSource(type);

                QString saveErr;
                if (aoi::saveCameraSettings(aoi::cameraSettingsPath(), cfg_, &saveErr)) {
                    AppLogger::instance().info(
                        QStringLiteral("[Settings] camera saved: %1 (source=%2 ip=%3 exposure=%4us gain=%5dB cropMode=%6 cropPct=%7%)")
                        .arg(aoi::cameraSettingsPath(), type, ip)
                        .arg(cfg_.exposureUs).arg(cfg_.gainDb, 0, 'f', 1)
                        .arg(cfg_.cropMode).arg(cfg_.cropPct));
                } else {
                    AppLogger::instance().warn(
                        QStringLiteral("[Settings] camera settings not saved: %1").arg(saveErr));
                }

                if (thread_) {
                    thread_->applyConfig(cfg_);
                }
        });
}

void MainWindow::setupStatusBar() {
    auto& lm = LanguageManager::instance();
    auto* bar = statusBar();
    bar->setSizeGripEnabled(false);


    logoutButton_ = new QPushButton(lm.text("action.logout"), this);
    logoutButton_->setObjectName("logoutButton");
    logoutButton_->setFlat(true);
    logoutButton_->setCursor(Qt::PointingHandCursor);
    bar->addWidget(logoutButton_, 0);

    currentUserLabel_ = new QLabel(this);
    currentUserLabel_->setObjectName("userBadge");
    bar->addWidget(currentUserLabel_, 0);

    statusMode_ = new QLabel(this);
    statusMode_->setObjectName("statusModePill");
    bar->addPermanentWidget(statusMode_, 0);
    bar->addPermanentWidget(makeStatusDivider(this), 0);

    statusCamera_ = new QLabel(this);
    statusCamera_->setObjectName("statusCameraLabel");
    statusCamera_->setText("0.0 " + lm.text("unit.fps"));
    bar->addPermanentWidget(statusCamera_, 0);
    bar->addPermanentWidget(makeStatusDivider(this), 0);

    clockLabel_ = new QLabel(this);
    clockLabel_->setObjectName("statusClockLabel");
    bar->addPermanentWidget(clockLabel_, 0);
}

void MainWindow::onLogoutClicked() {
    auto& auth = AuthService::instance();
    if (!auth.isLoggedIn()) return;

    AppLogger::instance().info(
        QString("[MainWindow] logout user=%1")
        .arg(SessionManager::instance().username()));
    auth.logout();

    Toast::showMessage(this, LanguageManager::instance().text("toastLogout"),
        Toast::Severity::Info, 2000);
    close();
}

void MainWindow::applyRoleToUi() {
    auto& sm = SessionManager::instance();
    const bool isAdmin = sm.isAdmin();

    if (motionAction_) motionAction_->setVisible(isAdmin);
    if (motionPage_)  motionPage_->setVisible(isAdmin);

    if (boundedAction_) boundedAction_->setVisible(isAdmin);
    if (boundedPage_)   boundedPage_->setVisible(isAdmin);

    if (modeAction_)  modeAction_->setVisible(isAdmin);
    if (importAction_) importAction_->setVisible(isAdmin);
    if (settingsAction_) settingsAction_->setVisible(isAdmin);
    if (roleCombo_) roleCombo_->setVisible(isAdmin);
}

void MainWindow::refreshSessionDisplay() {
    auto& sm = SessionManager::instance();
    auto& lm = LanguageManager::instance();
    if (currentUserLabel_) {
        if (sm.isLoggedIn()) {
            const QString roleStr = sm.isAdmin()
                ? lm.text("roleAdmin")
                : lm.text("roleOperator");
            currentUserLabel_->setText(
                lm.text("sessionUser").arg(sm.displayName(), roleStr));
        }
        else {
            currentUserLabel_->setText(lm.text("sessionUserUnknown"));
        }
    }
    if (logoutButton_) {
        logoutButton_->setText(lm.text("authLogout"));
        logoutButton_->setEnabled(sm.isLoggedIn());
    }
}


void MainWindow::setUserRole(UserRole role) {
    currentRole_ = role;
    const bool isEngineer = (role == UserRole::Engineer);

    settingsAction_->setEnabled(isEngineer);

    auto& lm = LanguageManager::instance();
    settingsAction_->setToolTip(isEngineer ? QString() : lm.text("tooltip.engineer_only"));

    if (role == UserRole::Operator) {
        const int currentIndex = stackedWidget_->currentIndex();
        if (currentIndex == 1 || currentIndex == 2 || currentIndex == 3 || currentIndex == 4) {
            stackedWidget_->setCurrentIndex(0);
            mainAction_->setChecked(true);
        }
    }
}

void MainWindow::applyModeToUi() {
    auto& mm = ModeManager::instance();
    auto& lm = LanguageManager::instance();
    const bool isProd = mm.isProd();
    const QString modeText = isProd ? lm.text("nav.mode.prod") : lm.text("nav.mode.dev");
    const QString modeCaption = lm.text("status.mode");

    modeAction_->setText(QString("%1: %2")
        .arg(modeCaption.contains(QLatin1String("%1")) ? modeCaption.arg(modeText) : modeCaption)
        .arg(modeCaption.contains(QLatin1String("%1")) ? QString() : modeText).trimmed());
    if (!modeCaption.contains(QLatin1String("%1"))) {
        modeAction_->setText(QString("%1 [%2]").arg(modeCaption, modeText));
    }
    else {
        modeAction_->setText(modeCaption.arg(modeText));
    }
    modeAction_->setChecked(isProd);

    if (auto* modeBtn = toolBar_->widgetForAction(modeAction_)) {
        modeBtn->setProperty("mode", isProd ? QStringLiteral("prod") : QStringLiteral("dev"));
        modeBtn->style()->unpolish(modeBtn);
        modeBtn->style()->polish(modeBtn);
    }

    // Settings, Motion and Bounded are engineering pages: usable only in Prod
    // mode by the Engineer role.
    const bool engineering = isProd && currentRole_ == UserRole::Engineer;
    const QString engineeringTip = isProd ? QString()
        : (currentRole_ == UserRole::Engineer ? lm.text("tooltip.prod_only")
            : lm.text("tooltip.engineer_only"));
    for (QAction* act : { settingsAction_, motionAction_, boundedAction_ }) {
        if (!act) continue;
        act->setEnabled(engineering);
        act->setToolTip(engineeringTip);
    }
    if (!engineering && stackedWidget_ && stackedWidget_->currentIndex() != 0) {
        stackedWidget_->setCurrentIndex(0);
        if (mainAction_) mainAction_->setChecked(true);
    }

    mainPage_->setProdMode(isProd);
    infoPanel_->setProdMode(isProd);

    mainPage_->setPreviewState(FrameView::State::NoSignal);
    resolutionReported_ = false;
    cameraConnected_ = false;
    latestFrame_ = {};
    mainPage_->setHint("");
    previewVisible_ = true;

    if (statusMode_) {
        const QString formatted = modeCaption.contains(QLatin1String("%1"))
            ? modeCaption.arg(modeText)
            : QStringLiteral("%1: %2").arg(modeCaption, modeText);
        statusMode_->setText(formatted);
        statusMode_->setProperty("mode", isProd ? QStringLiteral("prod") : QStringLiteral("dev"));
        statusMode_->style()->unpolish(statusMode_);
        statusMode_->style()->polish(statusMode_);
    }
}

void MainWindow::onCameraConnected(bool ok) {
    cameraConnected_ = ok;
    const auto state = ok ? FrameView::State::NoImage : FrameView::State::NoSignal;
    mainPage_->setPreviewState(state);
}

void MainWindow::connectSignals() {
    connect(navGroup_, &QActionGroup::triggered, this, [this](QAction* action) {
        stackedWidget_->setCurrentIndex(action->data().toInt());
        });

    connect(stackedWidget_, &QStackedWidget::currentChanged, this, &MainWindow::onPageChanged);

    connect(languageCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
        [this](int index) {
            const auto lang = static_cast<Language>(languageCombo_->itemData(index).toInt());
            LanguageManager::instance().setLanguage(lang);
        });

    connect(roleCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onRoleChanged);

    connect(importAction_, &QAction::triggered, this, &MainWindow::onImportTriggered);

    connect(modeAction_, &QAction::triggered, this, &MainWindow::onModeToggled);

    connect(mainPage_, &MainPage::startRequested, this, [this]() {
        AppLogger::instance().info("Start pressed - show preview");
        setPreviewVisible(true);
        });

    connect(mainPage_, &MainPage::stopRequested, this, [this]() {
        AppLogger::instance().info("Stop pressed - hide preview");
        setPreviewVisible(false);
        });

    connect(mainPage_, &MainPage::triggerRequested, this, [this]() {
        AppLogger::instance().info("Trigger pressed");
        if (currentProductType_.isEmpty()) {
            Toast::showMessage(this, LanguageManager::instance().text("toastProductLoaded"),
                Toast::Severity::Warning, 3000);
        }
        else {
            Toast::showMessage(this,
                LanguageManager::instance().text("toastInspectionStarted").arg(currentProductType_),
                Toast::Severity::Info, 1500);
        }
        InspectionRunner::instance().startInspection(latestFrame_, currentProductType_);
        });

    connect(infoPanel_, &InfoPanel::productTypeChanged, this, [this](const QString& name) {
        currentProductType_ = name;
        AppLogger::instance().info(QString("Product type changed to '%1'").arg(name));
        Toast::showMessage(this,
            LanguageManager::instance().text("toastProductLoaded").arg(name),
            Toast::Severity::Success, 2500);
        });

    connect(boundedPage_, &BoundedPage::overlaysChanged, this, &MainWindow::refreshOverlays);
    connect(boundedPage_, &BoundedPage::recipeSaved, this, [this](const QString& path) {
        AppLogger::instance().info(QString("Recipe saved from Bounded page: %1").arg(path));
        });
    // Product created / renamed / deleted on the Bounded page: refresh the
    // InfoPanel selector without restarting the app.
    connect(boundedPage_, &BoundedPage::productsChanged, this, [this]() {
        QString err;
        const QStringList products = Recipe::listAvailableProducts(&err);
        QString selected = currentProductType_;
        if (!products.contains(selected)) {
            selected = products.isEmpty() ? QString() : products.first();
        }
        infoPanel_->setProductTypes(products, selected);
        currentProductType_ = selected;
        AppLogger::instance().info(QStringLiteral("[Products] list refreshed: %1")
            .arg(products.isEmpty() ? QStringLiteral("(none)") : products.join(QStringLiteral(", "))));
        });
}

void MainWindow::onInspectionStateChanged(int stateInt) {
    const auto state = static_cast<InspectionState>(stateInt);
    mainPage_->setResultState([](InspectionState s) -> ResultState {
        switch (s) {
        case InspectionState::Idle: return ResultState::Idle;
        case InspectionState::Ready: return ResultState::Ready;
        case InspectionState::Capturing: return ResultState::Capturing;
        case InspectionState::Processing: return ResultState::Processing;
        case InspectionState::Pass: return ResultState::Pass;
        case InspectionState::Fail: return ResultState::Fail;
        }
        return ResultState::Idle;
        }(state));

    if (state == InspectionState::Ready) {
        if (!latestFrame_.isNull() && previewVisible_) {
            if (stackedWidget_->currentIndex() == 0) mainPage_->setPreviewImage(latestFrame_);
        }
        previewFrozen_ = false;
    }
}

void MainWindow::onInspectionCompleted(InspectionResult result) {
    auto& log = AppLogger::instance();

    // Calibration table: one row per Trigger with the raw ink numbers behind
    // the verdict (batch real boards, then retune refInkRatio / faintInkFactor).
    {
        QString calErr;
        if (!appendInkCalibrationRow(inkCalibrationCsvPath(),
                                     buildInkCalibrationRow(result), &calErr)) {
            log.warn(QStringLiteral("[Calibration] cannot append ink CSV: %1").arg(calErr));
        }
    }

    // The panel must never keep values from the previous board: clear it first and
    // let this scan fill in whatever it actually read. An empty value renders as
    // "---" through InfoPanel's own styling, so nothing is hidden from the operator.
    infoPanel_->setProductName(QString());
    infoPanel_->setFccId(QString());
    infoPanel_->setSerialId(QString());

    if (!result.valid) {
        log.warn(QStringLiteral("[Inspection] scan failed: %1").arg(result.error));
        log.info(QStringLiteral("[Panel] cleared (scan invalid)"));
        return;
    }
    log.info(QStringLiteral("[Inspection] %1 ROIs, %2 ms, overall=%3")
        .arg(result.rois.size()).arg(result.elapsedMs)
        .arg(result.overallPass ? QStringLiteral("PASS") : QStringLiteral("NG")));
    for (const auto& r : result.rois) {
        if (!r.error.isEmpty()) {
            log.warn(QStringLiteral("[Inspection] %1 (%2): %3").arg(r.name).arg(r.type).arg(r.error));
        }
        else if (r.type == QLatin1String("text")) {
            log.info(QStringLiteral("[Inspection] text %1: \"%2\" score=%3% pass=%4")
                .arg(r.name)
                .arg(r.text)
                .arg(r.score, 0, 'f', 1)
                .arg(r.pass ? QStringLiteral("yes") : QStringLiteral("no")));
        }
        else if (r.type == QLatin1String("logo")) {
            log.info(QStringLiteral("[Inspection] logo %1: score=%2 pass=%3")
                .arg(r.name)
                .arg(r.score, 0, 'f', 3)
                .arg(r.pass ? QStringLiteral("yes") : QStringLiteral("no")));
        }
    }

    QString productName = currentProductType_;
    QString fccId;
    QString serialId;
    for (const auto& r : result.rois) {
        if (!r.error.isEmpty()) continue;
        if (r.name == QLatin1String("productName")) {
            infoPanel_->setProductName(r.text);
            if (!r.text.trimmed().isEmpty()) productName = r.text.trimmed();
        }
        else if (r.name == QLatin1String("fccId")) {
            infoPanel_->setFccId(r.text);
            fccId = r.text.trimmed();
        }
        else if (r.name == QLatin1String("serialId")) {
            infoPanel_->setSerialId(r.text);
            serialId = r.text.trimmed();
        }
    }

    log.info(QStringLiteral("[Panel] product=\"%1\" fcc=\"%2\" serial=\"%3\"")
        .arg(productName.isEmpty() ? QStringLiteral("---") : productName)
        .arg(fccId.isEmpty() ? QStringLiteral("---") : fccId)
        .arg(serialId.isEmpty() ? QStringLiteral("---") : serialId));

    if (diagnosticsPage_) {
        diagnosticsPage_->setMesContext(serialId, productName);
    }

    if (mesClient_ && mesClient_->config().enabled) {
        if (!result.overallPass && mesClient_->config().sendOnPassOnly) {
            log.info(QStringLiteral("[MES] skipped (inspection NG)"));
        }
        else if (serialId.isEmpty()) {
            log.warn(QStringLiteral("[MES] skipped (PASS but serialId is empty)"));
            Toast::showMessage(this, QStringLiteral("MES skipped: empty serialId"),
                Toast::Severity::Warning, 3500);
        }
        else {
            MesPayload payload;
            payload.serial = serialId;
            payload.productId = productName;
            payload.fccId = fccId;
            payload.frameId = totalFrames_;
            payload.status = result.overallPass ? QStringLiteral("OK") : QStringLiteral("NG");
            payload.processingMs = result.elapsedMs;
            payload.isTest = false;

            for (const auto& r : result.rois) {
                if (!r.pass) {
                    MesDefect d;
                    d.defectClass = r.name.isEmpty() ? r.type : (r.type + QLatin1Char(':') + r.name);
                    d.confidence = r.score;
                    payload.defects.push_back(d);
                }
            }

            mesClient_->sendInspection(payload);
        }
    }
}


void MainWindow::onCountersChanged() {
    const auto& oee = OeeCounter::instance();
    infoPanel_->setOkCount(oee.okCount());
    infoPanel_->setNgCount(oee.ngCount());
    infoPanel_->setOee(oee.oee(), oee.availability(), oee.performance(), oee.quality());
    infoPanel_->setYield(oee.yieldPercent());
    if (mainPage_) {
        mainPage_->setOkCount(oee.okCount());
        mainPage_->setNgCount(oee.ngCount());
    }
}

void MainWindow::onLogEntryAdded(const QString& level, const QString& message) {
    diagnosticsPage_->appendLog(level, message);
}

void MainWindow::onImportTriggered() {
    auto& mm = ModeManager::instance();
    QStringList filters;
    QString title;
    if (mm.isDev()) {
        filters = QStringList() << "CSV (*.csv)" << "BMP (*.bmp)" << "All files (*)";
        title = LanguageManager::instance().text("action.import");
    }
    else {
        filters = QStringList() << "BMP (*.bmp)" << "All files (*)";
        title = LanguageManager::instance().text("import.image");
    }
    const QString path = QFileDialog::getOpenFileName(this, title, QString(), filters.join(";;"));
    if (path.isEmpty()) return;

    if (path.endsWith(".csv", Qt::CaseInsensitive)) {
        QString err;
        if (productData_->loadFromCsv(path, &err)) {
            infoPanel_->setLotCount(productData_->count());
            AppLogger::instance().info(QString("Loaded %1 product entries from %2")
                .arg(productData_->count()).arg(path));
        }
        else {
            AppLogger::instance().error(QString("CSV load failed: %1").arg(err));
        }
    }
    else if (path.endsWith(".bmp", Qt::CaseInsensitive)) {
        QImage img(path);
        if (!img.isNull()) {
            mainPage_->setPreviewImage(img);
            AppLogger::instance().info(QString("Loaded image %1 (%2x%3)")
                .arg(path).arg(img.width()).arg(img.height()));
        }
    }
}

void MainWindow::onModeToggled() {
    auto& mm = ModeManager::instance();
    mm.setMode(mm.isDev() ? AppMode::Prod : AppMode::Dev);
    AppLogger::instance().info(QString("Mode changed to %1")
        .arg(mm.isProd() ? "Prod" : "Dev"));
}

void MainWindow::onCaptureRequested() {
    if (latestFrame_.isNull()) {
        AppLogger::instance().warn("Capture requested but no frame available");
        return;
    }
    QImage frame = latestFrame_;
    const QString dir = QApplication::applicationDirPath() + "/captures";
    if (!QDir().mkpath(dir)) {
        AppLogger::instance().error("Cannot create captures dir");
        return;
    }
    AppLogger::instance().info("Capture requested, saving in background");
    (void)QtConcurrent::run([frame, dir, this]() {
        const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz");
        const QString path = QString("%1/cap_%2.bmp").arg(dir).arg(stamp);
        if (!frame.save(path, "BMP")) {
            QMetaObject::invokeMethod(this, [this, path]() {
                AppLogger::instance().error(QString("Capture save failed: %1").arg(path));
                }, Qt::QueuedConnection);
            return;
        }
        QMetaObject::invokeMethod(this, [this, path]() {
            onCaptureSaved(path);
            }, Qt::QueuedConnection);
        });
}

void MainWindow::onCaptureSaved(const QString& path) {
    AppLogger::instance().info(QString("Captured frame: %1 (%2x%3)")
        .arg(path).arg(latestFrame_.width()).arg(latestFrame_.height()));
    Toast::showMessage(this,
        LanguageManager::instance().text("toastCaptureSaved").arg(QFileInfo(path).fileName()),
        Toast::Severity::Success, 2500);
}

void MainWindow::refreshOverlays() {
    if (!boundedPage_ || !mainPage_) return;

    QVector<FrameView::Overlay> overlays;
    if (boundedPage_->overlayToMainEnabled()) {
        overlays = boundedPage_->overlays();
    }
    mainPage_->setOverlays(overlays);
}

void MainWindow::refreshCounters() { onCountersChanged(); }

QString MainWindow::findI18nPath() const {
    const QStringList candidates = {
        QApplication::applicationDirPath() + "/i18n",
        QApplication::applicationDirPath() + "/../i18n",
        QDir::currentPath() + "/app/i18n",
    };
    for (const QString& path : candidates) {
        if (QDir(path).exists("en.json")) return path;
    }
    return {};
}

/*
QString MainWindow::findThemePath() const {
    // Retained for backwards compatibility - returns the legacy theme.qss
    // file path (singular file) when it still exists. The active theme
    // loader uses ThemeLoader which reads the theme/ directory instead.
    const QStringList candidates = {
        QApplication::applicationDirPath() + "/theme.qss",
        QApplication::applicationDirPath() + "/../theme.qss",
        QDir::currentPath() + "/app/theme.qss",
    };
    for (const QString& path : candidates) {
        if (QFile::exists(path)) return path;
    }
    return {};
}
*/

void MainWindow::onFrame(const QImage& image, quint64 frameId) {
    (void)frameId;
    ++framesInInterval_;
    ++totalFrames_;

    if (fpsStartTime_ == 0) fpsStartTime_ = QDateTime::currentMSecsSinceEpoch();

    if (!resolutionReported_ && image.width() > 0 && image.height() > 0) {
        const QString actual = QString("%1 x %2").arg(image.width()).arg(image.height());
        diagnosticsPage_->setResolution(actual);
        resolutionReported_ = true;
    }

    latestFrame_ = image;

    if (boundedPage_) {
        boundedPage_->setFrameSize(image.size(), cfg_.cropMode == 1 ? cfg_.cropPct : 100);
        refreshOverlays();
    }

    if (previewVisible_) {
        const bool prodMode = ModeManager::instance().isProd();
        if (!firstFrameShown_ || prodMode) {
            if (stackedWidget_->currentIndex() == 0) mainPage_->setPreviewImage(image);
            firstFrameShown_ = true;
            previewFrozen_ = !prodMode;
        }
        else if (!previewFrozen_) {
            if (stackedWidget_->currentIndex() == 0) mainPage_->setPreviewImage(image);
            previewFrozen_ = true;
        }
    }

    auto& lm = LanguageManager::instance();
    statusCamera_->setText(QString("%1 x %2  |  %3 %4")
        .arg(image.width()).arg(image.height())
        .arg(currentFps_, 0, 'f', 1).arg(lm.text("unit.fps")));
}

void MainWindow::setPreviewVisible(bool visible) {
    previewVisible_ = visible;
    auto& lm = LanguageManager::instance();
    if (visible) {
        mainPage_->setHint("");
    }
    else {
        const QString hint = lm.text("hint.click_start");
        mainPage_->setHint(hint);
        mainPage_->setPreviewImage({});
    }
}

void MainWindow::onFailed(const QString& message) {
    auto& lm = LanguageManager::instance();
    statusCamera_->setText(lm.text("status.error").arg(message));
    AppLogger::instance().error(QString("FrameThread failed: %1").arg(message));

    if (mainPage_) mainPage_->setPreviewError(message);
}

void MainWindow::onPageChanged(int index) {
    navGroup_->actions().at(index)->setChecked(true);
}

void MainWindow::onLanguageChanged() {
    auto& lm = LanguageManager::instance();
    mainAction_->setText(lm.text("nav.main"));
    motionAction_->setText(lm.text("nav.motion"));
    diagnosticsAction_->setText(lm.text("nav.diagnostics"));
    boundedAction_->setText(lm.text("nav.bounded"));
    settingsAction_->setText(lm.text("nav.settings"));
    importAction_->setText(lm.text("action.import"));
    roleCombo_->setItemText(0, lm.text("role.operator"));
    roleCombo_->setItemText(1, lm.text("role.engineer"));

    infoPanel_->retranslate();
    mainPage_->retranslate();
    diagnosticsPage_->retranslate();
    settingsPage_->retranslate();
    boundedPage_->retranslate();
    refreshSessionDisplay();

    if (!latestFrame_.isNull()) {
        statusCamera_->setText(QString("%1 x %2  |  %3 %4")
            .arg(latestFrame_.width()).arg(latestFrame_.height())
            .arg(currentFps_, 0, 'f', 1).arg(lm.text("unit.fps")));
    }
    else {
        statusCamera_->setText(QString("0.0 %1").arg(lm.text("unit.fps")));
    }

    applyModeToUi();
}

void MainWindow::onRoleChanged(int index) {
    const auto role = static_cast<UserRole>(roleCombo_->itemData(index).toInt());
    setUserRole(role);
    applyModeToUi();
}

void MainWindow::updateClock() {
    clockLabel_->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
}

void MainWindow::updateFps() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (fpsStartTime_ == 0) { fpsStartTime_ = now; return; }
    const qint64 elapsed = now - fpsStartTime_;
    if (elapsed > 0) currentFps_ = framesInInterval_ * 1000.0 / static_cast<double>(elapsed);
    framesInInterval_ = 0;
    fpsStartTime_ = now;
    diagnosticsPage_->setInputFps(currentFps_);
    diagnosticsPage_->setFramesReceived(totalFrames_);
}

QString MainWindow::findMesConfigPath() const {
    const QStringList candidates = {
        QApplication::applicationDirPath() + "/mes_config.json",
        QApplication::applicationDirPath() + "/data/mes_config.json",
        QApplication::applicationDirPath() + "/../data/mes_config.json",
        QDir::currentPath() + "/data/mes_config.json",
        QDir::currentPath() + "/app/mes_config.json",
    };
    for (const QString& path : candidates) {
        if (QFile::exists(path)) return path;
    }
    return {};
}

void MainWindow::initMes() {
    mesClient_ = new MesClient(this);

    auto loadMes = [this](bool showToast) {
        const QString path = findMesConfigPath();
        QString err;
        if (path.isEmpty() || !mesClient_->loadConfig(path, &err)) {
            const QString msg = path.isEmpty() ? QStringLiteral("mes_config.json not found") : err;
            // A failed (re)load must not keep an older enabled config: fall back
            // to the safe default (enabled=false) so nothing is sent without a
            // valid mes_config.json.
            mesClient_->setConfig(MesConfig{});
            AppLogger::instance().warn(
                QStringLiteral("[MES] %1; MES disabled (enabled=false)").arg(msg));
            diagnosticsPage_->setMesConfigInfo(mesClient_->config());
            if (showToast) Toast::showMessage(this, msg, Toast::Severity::Warning, 3500);
            return;
        }
        diagnosticsPage_->setMesConfigInfo(mesClient_->config());
        if (showToast) {
            Toast::showMessage(this, QStringLiteral("MES config reloaded"), Toast::Severity::Info, 2000);
        }
        };

    loadMes(false);
    diagnosticsPage_->setMesContext(QString(), currentProductType_);

    connect(diagnosticsPage_, &DiagnosticsPage::reloadMesConfigRequested,
        this, [loadMes]() { loadMes(true); });

    connect(diagnosticsPage_, &DiagnosticsPage::testMesRequested,
        this, [this](const QString& serial, const QString& product) {
            MesPayload payload;
            payload.serial = serial;
            payload.productId = product;
            payload.fccId = QStringLiteral("TEST_FCC");
            payload.frameId = totalFrames_;
            payload.status = QStringLiteral("OK");
            payload.processingMs = 120;
            payload.isTest = true;
            mesClient_->sendInspection(payload);
        });

    connect(diagnosticsPage_, &DiagnosticsPage::queryMesRequested,
        this, [this](const QString& serial) {
            mesClient_->queryInspection(serial, /*byRequestId=*/false);
        });

    connect(mesClient_, &MesClient::sendingStarted,
        this, [this](const QString& serial, const QString& preview, bool isTest, bool isQuery) {
            AppLogger::instance().info(
                QStringLiteral("[MES] %1%2 key=%3 payload=%4")
                .arg(isQuery ? QStringLiteral("GET") : QStringLiteral("POST"), isTest ? QStringLiteral(" (TEST)") : QString(), serial, preview));
            diagnosticsPage_->onMesSendingStarted(serial, preview);
        });

    connect(mesClient_, &MesClient::queryFinished,
        this, [this](const MesResult& res) {
            diagnosticsPage_->onMesQueryFinished(res);

            if (res.ok || (res.httpOk && res.status == QLatin1String("NG"))) {
                AppLogger::instance().info(
                    QStringLiteral("[MES] query OK key=%1 status=%2 product=%3 http=%4 latency=%5ms")
                    .arg(res.serial, res.status, res.productId)
                    .arg(res.httpStatus)
                    .arg(res.latencyMs));
                Toast::showMessage(
                    this,
                    QStringLiteral("MES Query (%1): status=%2 product=%3")
                    .arg(res.serial)
                    .arg(res.status)
                    .arg(res.productId),
                    Toast::Severity::Info,
                    3000);
            }
            else {
                AppLogger::instance().warn(
                    QStringLiteral("[MES] query FAILED key=%1 httpOk=%2 httpStatus=%3 timedOut=%4 networkError=%5 latency=%6ms msg=%7")
                    .arg(res.serial)
                    .arg(res.httpOk)
                    .arg(res.httpStatus)
                    .arg(res.timedOut)
                    .arg(res.networkError)
                    .arg(res.latencyMs)
                    .arg(res.message));
                Toast::showMessage(
                    this,
                    QStringLiteral("MES failed: %1").arg(res.message),
                    Toast::Severity::Warning,
                    3500);
            }
        });

    connect(mesClient_, &MesClient::sendFinished,
        this, [this](const MesResult& res) {
            diagnosticsPage_->onMesSendFinished(res);

            if (res.ok) {
                AppLogger::instance().info(
                    QStringLiteral("[MES] send OK%1 key=%2 status=%3 http=%4 latency=%5ms msg=%6")
                    .arg(res.isTest ? QStringLiteral(" (TEST)") : QString(), res.serial, res.status)
                    .arg(res.httpStatus)
                    .arg(res.latencyMs)
                    .arg(res.message));
                Toast::showMessage(this,
                    QStringLiteral("MES OK (%1): %2").arg(res.serial, res.message),
                    Toast::Severity::Success, 2500);
            }
            else {
                AppLogger::instance().warn(
                    QStringLiteral("[MES] send FAILED%1 key=%2 httpOk=%3 httpStatus=%4 timedOut=%5 networkError=%6 status=%7 latency=%8ms msg=%9")
                    .arg(res.isTest ? QStringLiteral(" (TEST)") : QString(), res.serial)
                    .arg(res.httpOk)
                    .arg(res.httpStatus)
                    .arg(res.timedOut)
                    .arg(res.networkError)
                    .arg(res.status)
                    .arg(res.latencyMs)
                    .arg(res.message));
                Toast::showMessage(this,
                    QStringLiteral("MES ERROR: %1").arg(res.message),
                    Toast::Severity::Error, 6000);
                if (!res.isTest && mesClient_->config().failOnMesReject) {
                    mainPage_->setResultState(ResultState::Fail);
                }
            }
        });


}