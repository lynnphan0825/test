#include "AppLogger.h"

#include <QCoreApplication>

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

static void testLogLevels() {
    auto& l = AppLogger::instance();
    l.clear();
    l.info("hello");
    l.warn("careful");
    l.error("boom");

    const auto entries = l.entries();
    CHECK(entries.size() == 3);
    CHECK(entries[0].level == "INFO");
    CHECK(entries[0].message == "hello");
    CHECK(entries[1].level == "WARN");
    CHECK(entries[2].level == "ERROR");
}

static void testRingBufferCap() {
    auto& l = AppLogger::instance();
    l.clear();
    for (int i = 0; i < 600; ++i) l.info(QString("msg %1").arg(i));
    const auto entries = l.entries();
    CHECK(entries.size() <= 500);
    CHECK(entries.last().message == "msg 599");
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    (void)argv;
    testLogLevels();
    testRingBufferCap();
    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: AppLogger passed all checks\n");
    return 0;
}
