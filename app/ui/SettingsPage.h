#pragma once

#include <QFrame>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QDoubleSpinBox>

class SettingsPage : public QFrame {
    Q_OBJECT

public:
    explicit SettingsPage(QWidget* parent = nullptr);

    void setConnectionType(const QString& type);
    void setCameraModel(const QString& model);
    void setCameraIp(const QString& ip);
    void setExposure(int us);
    void setGain(double db);
    void setBlackLevel(int level);
    void setFrameRate(double fps);
    void retranslate();

signals:
    void applyRequested(const QString& type,
                        const QString& model,
                        const QString& ip,
                        int exposureUs,
                        double gainDb,
                        int blackLevel,
                        double frameRateFps);

private:
    QLabel* title_ = nullptr;
    QLabel* connectionLabel_ = nullptr;
    QComboBox* connectionCombo_ = nullptr;
    QLabel* modelLabel_ = nullptr;
    QComboBox* modelCombo_ = nullptr;
    QLabel* ipLabel_ = nullptr;
    QLineEdit* ipEdit_ = nullptr;
    QLabel* exposureLabel_ = nullptr;
    QSpinBox* exposureSpin_ = nullptr;
    QLabel* gainLabel_ = nullptr;
    QDoubleSpinBox* gainSpin_ = nullptr;
    QLabel* blackLevelLabel_ = nullptr;
    QSpinBox* blackLevelSpin_ = nullptr;
    QLabel* frameRateLabel_ = nullptr;
    QDoubleSpinBox* frameRateSpin_ = nullptr;
    QPushButton* applyButton_ = nullptr;
};
