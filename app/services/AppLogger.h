#pragma once

#include <QObject>
#include <QString>
#include <QVector>

class AppLogger : public QObject {
    Q_OBJECT

public:
    static AppLogger& instance();

    void info(const QString& msg);
    void warn(const QString& msg);
    void error(const QString& msg);

    struct Entry {
        QString level;
        QString message;
    };
    QVector<Entry> entries() const { return entries_; }
    void clear();
    void append(const QString& level, const QString& msg);

signals:
    void entryAdded(const Entry& e);

private:
    AppLogger() = default;
    QVector<Entry> entries_;
    static constexpr int kMaxEntries = 500;
};
