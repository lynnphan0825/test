#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>

class SettingsPage : public QFrame {
    Q_OBJECT

public:
    explicit SettingsPage(QWidget* parent = nullptr);

    void setConnectionType(const QString& type);
    void setCameraModel(const QString& model);
    void setCameraIp(const QString& ip);
    void setGigePacketSize(int bytes);
    void setExposure(int us);
    void setGain(double db);
    void setBlackLevel(int level);
    void setFrameRate(double fps);
    void setAutoWhiteBalanceOnce(bool enabled);
    void setCropPct(int pct);
    void setCropMode(int mode);
    void retranslate();

signals:
    void applyRequested(const QString& type,
        const QString& model,
        const QString& ip,
        int exposureUs,
        double gainDb,
        int blackLevel,
        double frameRateFps,
        int cropMode,
        int cropPct,
        bool autoWhiteBalanceOnce,
        int gigePacketSize);

private:
    QLabel* title_ = nullptr;
    QLabel* connectionLabel_ = nullptr;
    QComboBox* connectionCombo_ = nullptr;
    QLabel* modelLabel_ = nullptr;
    QComboBox* modelCombo_ = nullptr;
    QLabel* ipLabel_ = nullptr;
    QLineEdit* ipEdit_ = nullptr;
    QLabel* packetSizeLabel_ = nullptr;
    QComboBox* packetSizeCombo_ = nullptr;
    QLabel* exposureLabel_ = nullptr;
    QSpinBox* exposureSpin_ = nullptr;
    QLabel* gainLabel_ = nullptr;
    QDoubleSpinBox* gainSpin_ = nullptr;
    QLabel* blackLevelLabel_ = nullptr;
    QSpinBox* blackLevelSpin_ = nullptr;
    QLabel* frameRateLabel_ = nullptr;
    QDoubleSpinBox* frameRateSpin_ = nullptr;
    QCheckBox* autoWbCheck_ = nullptr;
    QLabel* cropModeLabel_ = nullptr;
    QComboBox* cropModeCombo_ = nullptr;
    QLabel* cropPctLabel_ = nullptr;
    QSlider* cropPctSlider_ = nullptr;
    QLabel* cropPctValueLabel_ = nullptr;
    QPushButton* applyButton_ = nullptr;
};