#pragma once

#include <QFrame>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>

class DiagnosticsPage : public QFrame {
    Q_OBJECT

public:
    explicit DiagnosticsPage(QWidget* parent = nullptr);

    void setCameraSource(const QString& source);
    void setResolution(const QString& resolution);
    void setInputFps(double fps);
    void setFramesReceived(quint64 count);
    void appendLog(const QString& level, const QString& message);
    void retranslate();

signals:
    void simulatePassRequested();
    void simulateFailRequested();

private:
    QLabel* createCaptionLabel(const QString& key);
    QLabel* createValueLabel();
    void renderValues();

    QLabel* sourceCaption_ = nullptr;
    QLabel* sourceLabel_ = nullptr;
    QLabel* resolutionCaption_ = nullptr;
    QLabel* resolutionLabel_ = nullptr;
    QLabel* fpsCaption_ = nullptr;
    QLabel* fpsLabel_ = nullptr;
    QLabel* framesCaption_ = nullptr;
    QLabel* framesLabel_ = nullptr;
    QPlainTextEdit* logEdit_ = nullptr;
    QPushButton* simulatePassButton_ = nullptr;
    QPushButton* simulateFailButton_ = nullptr;

    QString camSource_ = "--";
    QString camResolution_ = "--";
    double inputFps_ = 0.0;
    quint64 framesReceived_ = 0;
};
