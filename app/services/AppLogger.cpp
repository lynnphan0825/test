#include "AppLogger.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>

#include <cstdio>

namespace {
QMutex& logMutex() {
    static QMutex m;
    return m;
}
}

AppLogger& AppLogger::instance() {
    static AppLogger l;
    return l;
}

AppLogger::AppLogger() {
    const QString dir = QCoreApplication::applicationDirPath() + "/logs";
    QDir().mkpath(dir);
    const QString stamp = QDateTime::currentDateTime().toString("yyyy-MM-dd");
    logPath_ = dir + "/aoi-" + stamp + ".log";
    QFile::remove(logPath_ + ".old");
    QFile::rename(logPath_, logPath_ + ".old");
}

void AppLogger::info(const QString& msg)    { append(QStringLiteral("INFO"),  msg); }
void AppLogger::warn(const QString& msg)    { append(QStringLiteral("WARN"),  msg); }
void AppLogger::error(const QString& msg)   { append(QStringLiteral("ERROR"), msg); }
void AppLogger::clear() { entries_.clear(); }

void AppLogger::append(const QString& level, const QString& msg) {
    QMutexLocker lock(&logMutex());

    Entry e{level, msg};
    if (entries_.size() >= kMaxEntries) entries_.removeFirst();
    entries_.push_back(e);

    const QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz");
    const QString line = QStringLiteral("[%1] [%2] %3\n").arg(timestamp, level, msg);

    std::fprintf(stderr, "%s", qPrintable(line));

    QFile f(logPath_);
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&f);
        out << line;
        out.flush();
    } else {
        std::fprintf(stderr, "[AppLogger] cannot open log file %s: %s\n",
                     qPrintable(logPath_), qPrintable(f.errorString()));
    }

    emit entryAdded(e);
}
