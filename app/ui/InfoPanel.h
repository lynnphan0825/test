#pragma once

#include <QFrame>
#include <QLabel>

class InfoPanel : public QFrame {
    Q_OBJECT

public:
    explicit InfoPanel(QWidget* parent = nullptr);

    void setProductName(const QString& name);
    void setRecipeVersion(const QString& version);
    void setLotId(const QString& lotId);
    void setLotCount(int count);
    void setOkCount(int count);
    void setNgCount(int count);
    void setYield(double percent);
    void setOee(double total, double availability, double performance, double quality);
    void setCycleTimeMs(int ms);
    void setCameraResolution(const QString& resolution);
    void setCameraFps(double fps);
    void setProdMode(bool isProd);
    void retranslate();

private:
    QLabel* createSectionLabel(const QString& text);
    QLabel* createValueLabel();
    QLabel* createDisabledValueLabel();
    QFrame* createSeparator();
    void renderValues();

    QLabel* productSectionLabel_ = nullptr;
    QLabel* productNameLabel_ = nullptr;
    QLabel* recipeVersionLabel_ = nullptr;
    QLabel* lotIdLabel_ = nullptr;
    QLabel* lotCountLabel_ = nullptr;

    QLabel* resultSectionLabel_ = nullptr;
    QLabel* okCountLabel_ = nullptr;
    QLabel* ngCountLabel_ = nullptr;
    QLabel* yieldLabel_ = nullptr;

    QLabel* oeeSectionLabel_ = nullptr;
    QLabel* oeeALabelCaption_ = nullptr;
    QLabel* oeeALabel_ = nullptr;
    QLabel* oeePLabelCaption_ = nullptr;
    QLabel* oeePLabel_ = nullptr;
    QLabel* oeeQLabelCaption_ = nullptr;
    QLabel* oeeQLabel_ = nullptr;
    QLabel* oeeTotalLabelCaption_ = nullptr;
    QLabel* oeeTotalLabel_ = nullptr;

    QLabel* cycleSectionLabel_ = nullptr;
    QLabel* cycleTimeLabel_ = nullptr;

    QLabel* cameraSectionLabel_ = nullptr;
    QLabel* cameraResLabel_ = nullptr;
    QLabel* cameraFpsLabel_ = nullptr;

    QString productName_ = "Parrot_AOI_V2";
    QString recipeVersion_ = "v1.2.0";
    QString lotId_ = "LOT-2026-001";
    int lotCount_ = 0;
    int okCount_ = 0;
    int ngCount_ = 0;
    double yield_ = 100.0;
    int cycleMs_ = 0;
    QString camRes_ = "-- x --";
    double camFps_ = 0.0;
    double oeeTotal_ = 100.0;
    double oeeAvail_ = 100.0;
    double oeePerf_ = 100.0;
    double oeeQual_ = 100.0;
};
