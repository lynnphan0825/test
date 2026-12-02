#include "AppLogger.h"

#include <cstdio>

AppLogger& AppLogger::instance() {
    static AppLogger l;
    return l;
}

void AppLogger::info(const QString& msg)    { append(QStringLiteral("INFO"),  msg); }
void AppLogger::warn(const QString& msg)    { append(QStringLiteral("WARN"),  msg); }
void AppLogger::error(const QString& msg)   { append(QStringLiteral("ERROR"), msg); }
void AppLogger::clear() { entries_.clear(); }

void AppLogger::append(const QString& level, const QString& msg) {
    Entry e{level, msg};
    if (entries_.size() >= kMaxEntries) entries_.removeFirst();
    entries_.push_back(e);
    std::fprintf(stderr, "[%s] %s\n", qPrintable(level), qPrintable(msg));
    emit entryAdded(e);
}
