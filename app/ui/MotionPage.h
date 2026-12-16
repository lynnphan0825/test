#pragma once

#include <QFrame>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QSpinBox>

#include "MotionService.h"

class QLabel;
class QComboBox;

class MotionPage : public QFrame {
    Q_OBJECT

public:
    explicit MotionPage(QWidget* parent = nullptr);
    void retranslate();

private slots:
    void refreshAxes();
    void refreshStatus();
    void onMoveClicked();
    void onHomeClicked();
    void onStopClicked();
    void onEstopClicked();
    void onJogPlus(int axis);
    void onJogMinus(int axis);
    void onAxisSelected(int index);
    void onPositionChanged(int axis, double pos);
    void onMotionStateChanged(MotionService::State s);

private:
    void setupUi();

    QLabel* titleLabel_ = nullptr;
    QLabel* axisLabel_ = nullptr;
    QComboBox* axisCombo_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QLabel* errorLabel_ = nullptr;
    QLabel* nameLabel_ = nullptr;
    QLabel* posLabel_ = nullptr;
    QLabel* targetLabel_ = nullptr;
    QLabel* servoLabel_ = nullptr;
    QLabel* movingLabel_ = nullptr;

    QLabel* tgtXLabel_ = nullptr;
    QDoubleSpinBox* tgtXSpin_ = nullptr;
    QLabel* tgtYLabel_ = nullptr;
    QDoubleSpinBox* tgtYSpin_ = nullptr;
    QLabel* tgtZLabel_ = nullptr;
    QDoubleSpinBox* tgtZSpin_ = nullptr;
    QLabel* speedLabel_ = nullptr;
    QDoubleSpinBox* speedSpin_ = nullptr;
    QLabel* jogStepLabel_ = nullptr;
    QDoubleSpinBox* jogStepSpin_ = nullptr;

    QPushButton* moveBtn_ = nullptr;
    QPushButton* homeBtn_ = nullptr;
    QPushButton* stopBtn_ = nullptr;
    QPushButton* estopBtn_ = nullptr;

    QPushButton* jogXPlus_ = nullptr;
    QPushButton* jogXMinus_ = nullptr;
    QPushButton* jogYPlus_ = nullptr;
    QPushButton* jogYMinus_ = nullptr;
    QPushButton* jogZPlus_ = nullptr;
    QPushButton* jogZMinus_ = nullptr;

    int currentAxisId_ = -1;
};