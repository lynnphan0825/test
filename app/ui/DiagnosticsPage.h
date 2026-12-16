#pragma once

#include <QFrame>
#include <QLabel>
#include <QPlainTextEdit>
#include <QString>
#include <QVector>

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

    QLabel* sourceCaption_ = nullptr;
    QLabel* sourceLabel_ = nullptr;
    QLabel* resolutionCaption_ = nullptr;
    QLabel* resolutionLabel_ = nullptr;
    QLabel* fpsCaption_ = nullptr;
    QLabel* fpsLabel_ = nullptr;
    QLabel* framesCaption_ = nullptr;
    QLabel* framesLabel_ = nullptr;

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