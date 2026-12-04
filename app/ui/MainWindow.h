#pragma once

#include <QAction>
#include <QActionGroup>
#include <QComboBox>
#include <QLabel>
#include <QMainWindow>
#include <QStackedWidget>
#include <QTimer>

#include "aoi/CameraConfig.h"

class FrameThread;
class InfoPanel;
class MainPage;
class CameraPage;
class RecipePage;
class DiagnosticsPage;
class SettingsPage;
class ProductData;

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
    void onLanguageChanged();
    void onRoleChanged(int index);
    void onModeToggled();
    void onImportTriggered();
    void onInspectionStateChanged(int state);
    void onCountersChanged();
    void onLogEntryAdded(const QString& level, const QString& message);
    void updateClock();
    void updateFps();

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

    aoi::CameraConfig cfg_;
    FrameThread* thread_ = nullptr;

    QToolBar* toolBar_ = nullptr;
    QActionGroup* navGroup_ = nullptr;
    QAction* mainAction_ = nullptr;
    QAction* cameraAction_ = nullptr;
    QAction* recipeAction_ = nullptr;
    QAction* diagnosticsAction_ = nullptr;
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
    RecipePage* recipePage_ = nullptr;
    DiagnosticsPage* diagnosticsPage_ = nullptr;
    SettingsPage* settingsPage_ = nullptr;

    ProductData* productData_ = nullptr;

    QLabel* statusCamera_ = nullptr;
    QLabel* statusRecipe_ = nullptr;
    QLabel* statusMode_ = nullptr;
    QLabel* clockLabel_ = nullptr;

    QTimer* clockTimer_ = nullptr;
    QTimer* fpsTimer_ = nullptr;

    UserRole currentRole_ = UserRole::Operator;
    int framesInInterval_ = 0;
    qint64 fpsStartTime_ = 0;
    quint64 totalFrames_ = 0;
    double currentFps_ = 0.0;
    bool resolutionReported_ = false;
};
