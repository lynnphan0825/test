#pragma once

#include <QFrame>
#include <QLabel>
#include <QStringList>

class QComboBox;
class QVBoxLayout;

class InfoPanel : public QFrame {
    Q_OBJECT

public:
    explicit InfoPanel(QWidget* parent = nullptr);

    void setProductName(const QString& name);
    void setFccId(const QString& id);
    void setSerialId(const QString& id);
    void setLotCount(int count);
    void setOkCount(int count);
    void setNgCount(int count);
    void setYield(double percent);
    void setOee(double total, double availability, double performance, double quality);
    void setCycleTimeMs(int lastMs, double averageMs, int samples);
    void setProdMode(bool isProd);
    void retranslate();

    void setProductTypes(const QStringList& names, const QString& selected);
    QString currentProductType() const;

signals:
    void productTypeChanged(const QString& name);

private:
    QFrame* createCard();
    QFrame* createHairline();
    QLabel* createSectionLabel(const QString& text);
    QLabel* createKeyLabel();
    QLabel* createValueLabel(bool selectable = false);
    QLabel* createOeeValueLabel();
    void addKeyValueRow(QVBoxLayout* cardLayout, QLabel* keyLabel, QLabel* valueLabel);
    void renderValues();

    QLabel* productSectionLabel_ = nullptr;
    QLabel* productTypeLabel_ = nullptr;
    QComboBox* productTypeCombo_ = nullptr;
    QLabel* productNameCaption_ = nullptr;
    QLabel* productNameLabel_ = nullptr;
    QLabel* fccIdCaption_ = nullptr;
    QLabel* fccIdLabel_ = nullptr;
    QLabel* serialIdCaption_ = nullptr;
    QLabel* serialIdLabel_ = nullptr;
    QLabel* lotCountCaption_ = nullptr;
    QLabel* lotCountLabel_ = nullptr;

    QLabel* resultSectionLabel_ = nullptr;
    QLabel* okCaption_ = nullptr;
    QLabel* okCountLabel_ = nullptr;
    QLabel* ngCaption_ = nullptr;
    QLabel* ngCountLabel_ = nullptr;
    QLabel* yieldCaption_ = nullptr;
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
    QLabel* cycleTimeCaption_ = nullptr;
    QLabel* cycleTimeLabel_ = nullptr;

    QString productName_ = "---";
    QString fccId_ = "---";
    QString serialId_ = "---";
    int lotCount_ = 0;
    int okCount_ = 0;
    int ngCount_ = 0;
    double yield_ = 100.0;
    int cycleMs_ = 0;
    double cycleAvgMs_ = 0.0;
    int cycleSamples_ = 0;
    double oeeTotal_ = 100.0;
    double oeeAvail_ = 100.0;
    double oeePerf_ = 100.0;
    double oeeQual_ = 100.0;
};