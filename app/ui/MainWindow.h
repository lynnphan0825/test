#pragma once

#include <QAction>
#include <QActionGroup>
#include <QComboBox>
#include <QImage>
#include <QLabel>
#include <QMainWindow>
#include <QStackedWidget>
#include <QPushButton>
#include <QTimer>

#include "SessionManager.h"
#include "InspectionTypes.h"
#include "aoi/CameraConfig.h"

class FrameThread;
class InfoPanel;
class MainPage;
class CameraPage;
class MotionPage;
class DiagnosticsPage;
class SettingsPage;
class BoundedPage;
class ProductData;
class MesClient;

enum class UserRole { Operator, Engineer };

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(aoi::CameraConfig cfg, QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void onFrame(const QImage& image, quint64 frameId);
    void onFailed(const QString& message);
    void onPageChanged(int index);
    void onCameraConnected(bool ok);
    void setPreviewVisible(bool visible);
    void onLanguageChanged();
    void onRoleChanged(int index);
    void onModeToggled();
    void onImportTriggered();
    void onInspectionStateChanged(int state);
    void onInspectionCompleted(InspectionResult result);
    void onCountersChanged();
    void onLogEntryAdded(const QString& level, const QString& message);
    void updateClock();
    void updateFps();
    void onLogoutClicked();
    void applyRoleToUi();
    void refreshSessionDisplay();

private:
    void setupUi();
    void setupToolBar();
    void setupCentralWidget();
    void setupStatusBar();
    void loadStyleSheet();
    void setUserRole(UserRole role);
    void connectSignals();
    void refreshCounters();
    void applyModeToUi();
    QString findI18nPath() const;
    QString findThemePath() const;
    void refreshOverlays();
    QString findMesConfigPath() const;
    void initMes();
    MesClient* mesClient_ = nullptr;

    aoi::CameraConfig cfg_;
    FrameThread* thread_ = nullptr;

    QToolBar* toolBar_ = nullptr;
    QActionGroup* navGroup_ = nullptr;
    QAction* mainAction_ = nullptr;
    QAction* cameraAction_ = nullptr;
    QAction* motionAction_ = nullptr;
    QAction* diagnosticsAction_ = nullptr;
    QAction* boundedAction_ = nullptr;
    QAction* settingsAction_ = nullptr;
    QAction* modeAction_ = nullptr;
    QAction* importAction_ = nullptr;
    QComboBox* languageCombo_ = nullptr;
    QComboBox* roleCombo_ = nullptr;

    QWidget* centralWidget_ = nullptr;
    InfoPanel* infoPanel_ = nullptr;
    QStackedWidget* stackedWidget_ = nullptr;
    MainPage* mainPage_ = nullptr;
    CameraPage* cameraPage_ = nullptr;
    MotionPage* motionPage_ = nullptr;
    DiagnosticsPage* diagnosticsPage_ = nullptr;
    SettingsPage* settingsPage_ = nullptr;
    BoundedPage* boundedPage_ = nullptr;

    ProductData* productData_ = nullptr;
    QString currentProductType_;

    QLabel* statusCamera_ = nullptr;
    QLabel* statusMode_ = nullptr;
    QLabel* clockLabel_ = nullptr;
    QLabel* currentUserLabel_ = nullptr;
    QPushButton* logoutButton_ = nullptr;

    QTimer* clockTimer_ = nullptr;
    QTimer* fpsTimer_ = nullptr;

    UserRole currentRole_ = UserRole::Operator;


    int framesInInterval_ = 0;
    qint64 fpsStartTime_ = 0;
    quint64 totalFrames_ = 0;
    double currentFps_ = 0.0;
    bool resolutionReported_ = false;
    bool cameraConnected_ = false;
    QImage latestFrame_;
    bool previewVisible_ = true;
    // Freeze preview between triggers so the displayed image matches the frame
    // being inspected. First frame is shown unconditionally, then the display
    // is held until InspectionRunner returns to Ready (end of a cycle).
    bool previewFrozen_ = true;
    bool firstFrameShown_ = false;
    void onCaptureRequested();
    void onCaptureSaved(const QString& path);
    QString saveCapture(const QImage& image, const QString& ext);
};
