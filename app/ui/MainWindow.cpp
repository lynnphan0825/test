#include "MainWindow.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QStatusBar>
#include <QToolBar>

#include "CameraPage.h"
#include "DiagnosticsPage.h"
#include "FrameThread.h"
#include "InfoPanel.h"
#include "LanguageManager.h"
#include "MainPage.h"
#include "RecipePage.h"
#include "SettingsPage.h"

MainWindow::MainWindow(aoi::CameraConfig cfg, QWidget* parent)
    : QMainWindow(parent), cfg_(std::move(cfg)) {
    setWindowTitle("AoiSystem");
    setMinimumSize(1280, 800);
    resize(1440, 900);

    loadStyleSheet();
    setupUi();
    setupToolBar();
    setupCentralWidget();
    setupStatusBar();
    connectSignals();

    thread_ = new FrameThread(cfg_, this);
    connect(thread_, &FrameThread::frameReady, this, &MainWindow::onFrame);
    connect(thread_, &FrameThread::failed, this, &MainWindow::onFailed);
    thread_->start();

    mainPage_->setFrameThread(thread_);

    clockTimer_ = new QTimer(this);
    connect(clockTimer_, &QTimer::timeout, this, &MainWindow::updateClock);
    clockTimer_->start(1000);
    updateClock();

    fpsTimer_ = new QTimer(this);
    connect(fpsTimer_, &QTimer::timeout, this, &MainWindow::updateFps);
    fpsTimer_->start(1000);

    auto& lm = LanguageManager::instance();
    connect(&lm, &LanguageManager::languageChanged, this, &MainWindow::onLanguageChanged);

    setUserRole(UserRole::Operator);
    stackedWidget_->setCurrentIndex(0);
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
    toolBar_->setMovable(false);
    toolBar_->setIconSize({16, 16});
    toolBar_->setToolButtonStyle(Qt::ToolButtonTextOnly);

    navGroup_ = new QActionGroup(this);
    navGroup_->setExclusive(true);

    auto& lm = LanguageManager::instance();

    mainAction_ = new QAction(lm.text("nav.main"), this);
    mainAction_->setCheckable(true);
    mainAction_->setData(0);
    cameraAction_ = new QAction(lm.text("nav.camera"), this);
    cameraAction_->setCheckable(true);
    cameraAction_->setData(1);
    recipeAction_ = new QAction(lm.text("nav.recipe"), this);
    recipeAction_->setCheckable(true);
    recipeAction_->setData(2);
    diagnosticsAction_ = new QAction(lm.text("nav.diagnostics"), this);
    diagnosticsAction_->setCheckable(true);
    diagnosticsAction_->setData(3);
    settingsAction_ = new QAction(lm.text("nav.settings"), this);
    settingsAction_->setCheckable(true);
    settingsAction_->setData(4);

    navGroup_->addAction(mainAction_);
    navGroup_->addAction(cameraAction_);
    navGroup_->addAction(recipeAction_);
    navGroup_->addAction(diagnosticsAction_);
    navGroup_->addAction(settingsAction_);

    toolBar_->addAction(mainAction_);
    toolBar_->addAction(cameraAction_);
    toolBar_->addAction(recipeAction_);
    toolBar_->addAction(diagnosticsAction_);
    toolBar_->addAction(settingsAction_);

    toolBar_->addSeparator();

    languageCombo_ = new QComboBox(this);
    languageCombo_->addItem(lm.text("lang.en"), static_cast<int>(Language::English));
    languageCombo_->addItem(lm.text("lang.vi"), static_cast<int>(Language::Vietnamese));
    languageCombo_->addItem(lm.text("lang.zh"), static_cast<int>(Language::Chinese));
    languageCombo_->setCurrentIndex(1);
    languageCombo_->setMinimumWidth(120);
    toolBar_->addWidget(languageCombo_);

    roleCombo_ = new QComboBox(this);
    roleCombo_->addItem(lm.text("role.operator"), static_cast<int>(UserRole::Operator));
    roleCombo_->addItem(lm.text("role.engineer"), static_cast<int>(UserRole::Engineer));
    roleCombo_->setCurrentIndex(0);
    roleCombo_->setMinimumWidth(120);
    toolBar_->addWidget(roleCombo_);

    auto* spacer = new QWidget(this);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolBar_->addWidget(spacer);
}

void MainWindow::setupCentralWidget() {
    centralWidget_ = new QWidget(this);
    setCentralWidget(centralWidget_);

    auto* layout = new QHBoxLayout(centralWidget_);
    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 0);

    infoPanel_ = new InfoPanel(this);
    layout->addWidget(infoPanel_);

    stackedWidget_ = new QStackedWidget(this);
    layout->addWidget(stackedWidget_, 1);

    mainPage_ = new MainPage(this);
    cameraPage_ = new CameraPage(this);
    recipePage_ = new RecipePage(this);
    diagnosticsPage_ = new DiagnosticsPage(this);
    settingsPage_ = new SettingsPage(this);

    stackedWidget_->addWidget(mainPage_);
    stackedWidget_->addWidget(cameraPage_);
    stackedWidget_->addWidget(recipePage_);
    stackedWidget_->addWidget(diagnosticsPage_);
    stackedWidget_->addWidget(settingsPage_);

    const QString res = QString::number(cfg_.width > 0 ? cfg_.width : 5472) + " x " +
                        QString::number(cfg_.height > 0 ? cfg_.height : 3648);
    cameraPage_->setCameraSource(QString::fromStdString(cfg_.source));
    cameraPage_->setCameraIp(QString::fromStdString(cfg_.ip));
    cameraPage_->setCameraExposure(static_cast<int>(cfg_.exposureUs));
    cameraPage_->setCameraGain(cfg_.gainDb);
    cameraPage_->setCameraBlackLevel(cfg_.blackLevel);
    cameraPage_->setCameraFrameRate(cfg_.frameRateFps);
    cameraPage_->setCameraResolution(res);

    diagnosticsPage_->setCameraSource(QString::fromStdString(cfg_.source));
    diagnosticsPage_->setResolution(res);
}

void MainWindow::setupStatusBar() {
    auto& lm = LanguageManager::instance();
    auto* bar = statusBar();
    bar->setSizeGripEnabled(false);

    statusCamera_ = new QLabel(this);
    statusCamera_->setObjectName("valueLabel");
    statusCamera_->setText("0.0 " + lm.text("unit.fps"));
    bar->addPermanentWidget(statusCamera_, 0);

    statusRecipe_ = new QLabel(this);
    statusRecipe_->setText(lm.text("status.recipe_id").arg("--"));
    bar->addPermanentWidget(statusRecipe_, 0);

    clockLabel_ = new QLabel(this);
    clockLabel_->setObjectName("valueLabel");
    bar->addPermanentWidget(clockLabel_, 0);
}

void MainWindow::loadStyleSheet() {
    const QString themePath = findThemePath();
    if (!themePath.isEmpty()) {
        QFile file(themePath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qApp->setStyleSheet(QString::fromUtf8(file.readAll()));
        }
    }
}

void MainWindow::setUserRole(UserRole role) {
    currentRole_ = role;
    const bool isEngineer = (role == UserRole::Engineer);

    cameraAction_->setEnabled(isEngineer);
    settingsAction_->setEnabled(isEngineer);

    cameraAction_->setToolTip(isEngineer ? QString() : LanguageManager::instance().tr("tooltip.engineer_only"));
    settingsAction_->setToolTip(isEngineer ? QString() : LanguageManager::instance().tr("tooltip.engineer_only"));

    if (role == UserRole::Operator) {
        const int currentIndex = stackedWidget_->currentIndex();
        if (currentIndex == 1 || currentIndex == 4) {
            stackedWidget_->setCurrentIndex(0);
            mainAction_->setChecked(true);
        }
    }
}

void MainWindow::connectSignals() {
    connect(navGroup_, &QActionGroup::triggered, this, [this](QAction* action) {
        stackedWidget_->setCurrentIndex(action->data().toInt());
    });

    connect(stackedWidget_, &QStackedWidget::currentChanged, this, &MainWindow::onPageChanged);

    connect(languageCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        const auto lang = static_cast<Language>(languageCombo_->itemData(index).toInt());
        LanguageManager::instance().setLanguage(lang);
    });

    connect(roleCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onRoleChanged);

    connect(mainPage_, &MainPage::startRequested, this, [this]() {
        mainPage_->setResultState(ResultState::Ready);
    });

    connect(mainPage_, &MainPage::stopRequested, this, [this]() {
        mainPage_->setResultState(ResultState::Idle);
    });

    connect(mainPage_, &MainPage::triggerRequested, this, [this]() {
        mainPage_->setResultState(ResultState::Capturing);
        QTimer::singleShot(500, this, [this]() {
            mainPage_->setResultState(ResultState::Processing);
            QTimer::singleShot(500, this, [this]() {
                mainPage_->setResultState(ResultState::Ready);
            });
        });
    });

    connect(diagnosticsPage_, &DiagnosticsPage::simulatePassRequested, this, [this]() {
        mainPage_->setResultState(ResultState::Pass);
        mainPage_->setOkCount(mainPage_->okCount() + 1);
        refreshCounters();
        QTimer::singleShot(2000, this, [this]() {
            mainPage_->setResultState(ResultState::Ready);
        });
    });

    connect(diagnosticsPage_, &DiagnosticsPage::simulateFailRequested, this, [this]() {
        mainPage_->setResultState(ResultState::Fail);
        mainPage_->setNgCount(mainPage_->ngCount() + 1);
        refreshCounters();
        QTimer::singleShot(2000, this, [this]() {
            mainPage_->setResultState(ResultState::Ready);
        });
    });
}

void MainWindow::refreshCounters() {
    const int ok = mainPage_->okCount();
    const int ng = mainPage_->ngCount();
    const int total = ok + ng;

    infoPanel_->setOkCount(ok);
    infoPanel_->setNgCount(ng);
    infoPanel_->setYield(total > 0 ? (ok * 100.0 / total) : 100.0);
}

QString MainWindow::findI18nPath() const {
    const QStringList candidates = {
        QApplication::applicationDirPath() + "/i18n",
        QApplication::applicationDirPath() + "/../i18n",
        QDir::currentPath() + "/app/i18n",
    };

    for (const QString& path : candidates) {
        if (QDir(path).exists("en.json")) {
            return path;
        }
    }
    return {};
}

QString MainWindow::findThemePath() const {
    const QStringList candidates = {
        QApplication::applicationDirPath() + "/theme.qss",
        QApplication::applicationDirPath() + "/../theme.qss",
        QDir::currentPath() + "/app/theme.qss",
    };

    for (const QString& path : candidates) {
        if (QFile::exists(path)) {
            return path;
        }
    }
    return {};
}

void MainWindow::onFrame(const QImage& image, quint64 frameId) {
    ++framesInInterval_;
    ++totalFrames_;

    if (fpsStartTime_ == 0) {
        fpsStartTime_ = QDateTime::currentMSecsSinceEpoch();
    }

    if (!resolutionReported_ && image.width() > 0 && image.height() > 0) {
        const QString actual = QString("%1 x %2").arg(image.width()).arg(image.height());
        infoPanel_->setCameraResolution(actual);
        diagnosticsPage_->setResolution(actual);
        resolutionReported_ = true;
    }

    if (stackedWidget_->currentIndex() == 0) {
        mainPage_->setPreviewImage(image);
    }

    if (stackedWidget_->currentIndex() == 1) {
        cameraPage_->setPreviewImage(image);
    }

    const int w = image.width();
    const int h = image.height();
    auto& lm = LanguageManager::instance();
    statusCamera_->setText(QString("%1 x %2  |  %3 %4").arg(w).arg(h).arg(currentFps_, 0, 'f', 1).arg(lm.text("unit.fps")));
}

void MainWindow::onFailed(const QString& message) {
    statusCamera_->setText(LanguageManager::instance().tr("status.error").arg(message));
}

void MainWindow::onPageChanged(int index) {
    navGroup_->actions().at(index)->setChecked(true);

    if (index == 0) {
        statusRecipe_->setText(LanguageManager::instance().tr("status.recipe_id").arg("REC-001"));
    }
}

void MainWindow::onLanguageChanged() {
    auto& lm = LanguageManager::instance();

    mainAction_->setText(lm.text("nav.main"));
    cameraAction_->setText(lm.text("nav.camera"));
    recipeAction_->setText(lm.text("nav.recipe"));
    diagnosticsAction_->setText(lm.text("nav.diagnostics"));
    settingsAction_->setText(lm.text("nav.settings"));

    roleCombo_->setItemText(0, lm.text("role.operator"));
    roleCombo_->setItemText(1, lm.text("role.engineer"));

    cameraAction_->setToolTip(currentRole_ == UserRole::Engineer ? QString() : lm.text("tooltip.engineer_only"));
    settingsAction_->setToolTip(currentRole_ == UserRole::Engineer ? QString() : lm.text("tooltip.engineer_only"));

    infoPanel_->retranslate();
    mainPage_->retranslate();
    cameraPage_->retranslate();
    recipePage_->retranslate();
    diagnosticsPage_->retranslate();
    settingsPage_->retranslate();

    statusRecipe_->setText(lm.text("status.recipe_id").arg("REC-001"));
    statusCamera_->setText(QString("0.0 %1").arg(lm.text("unit.fps")));
}

void MainWindow::onRoleChanged(int index) {
    const auto role = static_cast<UserRole>(roleCombo_->itemData(index).toInt());
    setUserRole(role);
}

void MainWindow::updateClock() {
    clockLabel_->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
}

void MainWindow::updateFps() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (fpsStartTime_ == 0) {
        fpsStartTime_ = now;
        return;
    }

    const qint64 elapsed = now - fpsStartTime_;
    if (elapsed > 0) {
        currentFps_ = framesInInterval_ * 1000.0 / static_cast<double>(elapsed);
    }

    framesInInterval_ = 0;
    fpsStartTime_ = now;

    infoPanel_->setCameraFps(currentFps_);
    diagnosticsPage_->setInputFps(currentFps_);
    diagnosticsPage_->setFramesReceived(totalFrames_);
}
