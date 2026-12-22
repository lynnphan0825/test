#pragma once

#include <QFrame>
#include <QLabel>
#include <QPlainTextEdit>
#include <QString>
#include <QVector>

#include "MesClient.h"

class QCheckBox;
class QComboBox;
class QLineEdit;
class QPushButton;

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

    void setMesConfigInfo(const MesConfig& cfg);
    void setMesContext(const QString& serial, const QString& product);
    void onMesSendingStarted(const QString& serial, const QString& requestPreview);
    void onMesSendFinished(const MesResult& result);

    void onMesQueryFinished(const MesResult& result);

signals:
    void testMesRequested(const QString& serial, const QString& product);
    void reloadMesConfigRequested();
    void queryMesRequested(const QString& serial);


private:
    struct LogEntry {
        QString timestamp;
        QString level;
        QString message;
    };

    QLabel* createCaptionLabel(const QString& key);
    QLabel* createValueLabel();
    bool matchesFilter(const LogEntry& entry) const;
    void appendFormattedEntry(const LogEntry& entry);
    void rebuildLogView();
    void updateBadges();
    void renderValues();
    void onCopyLogs();
    void onClearLogs();
    void onOpenLogFolder();
    void setMesPillState(const QString& text, const QString& state);

    QLabel* sourceCaption_ = nullptr;
    QLabel* sourceLabel_ = nullptr;
    QLabel* resolutionCaption_ = nullptr;
    QLabel* resolutionLabel_ = nullptr;
    QLabel* fpsCaption_ = nullptr;
    QLabel* fpsLabel_ = nullptr;
    QLabel* framesCaption_ = nullptr;
    QLabel* framesLabel_ = nullptr;

    // MES Test & Monitor
    QLabel* mesEndpointBadge_ = nullptr;
    QLabel* mesStatusPill_ = nullptr;
    QLineEdit* mesSerialEdit_ = nullptr;
    QLineEdit* mesProductEdit_ = nullptr;
    QPushButton* mesTestButton_ = nullptr;
    QPushButton* mesReloadButton_ = nullptr;
    QPushButton* mesQueryButton_ = nullptr;
    QLabel* mesRequestLabel_ = nullptr;
    QLabel* mesResponseLabel_ = nullptr;
    QString lastAutoSerial_;
    QString lastAutoProduct_;

    // Log viewer
    QComboBox* levelFilterCombo_ = nullptr;
    QLineEdit* searchEdit_ = nullptr;
    QLabel* warnBadge_ = nullptr;
    QLabel* errorBadge_ = nullptr;
    QCheckBox* autoScrollCheck_ = nullptr;
    QPushButton* copyButton_ = nullptr;
    QPushButton* clearButton_ = nullptr;
    QPushButton* openFolderButton_ = nullptr;
    QPlainTextEdit* logEdit_ = nullptr;
    QLabel* logPathLabel_ = nullptr;

    QString camSource_ = "--";
    QString camResolution_ = "--";
    double inputFps_ = 0.0;
    quint64 framesReceived_ = 0;

    QVector<LogEntry> entries_;
    int warnCount_ = 0;
    int errorCount_ = 0;
};