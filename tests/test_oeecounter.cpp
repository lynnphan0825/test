#include "OeeCounter.h"

#include <QCoreApplication>

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

static void testInitialState() {
    auto& c = OeeCounter::instance();
    c.reset();
    CHECK(c.okCount() == 0);
    CHECK(c.ngCount() == 0);
    CHECK(c.total() == 0);
    CHECK(c.yieldPercent() == 100.0);
}

static void testCounters() {
    auto& c = OeeCounter::instance();
    c.reset();
    c.recordOk();
    c.recordOk();
    c.recordNg();
    CHECK(c.okCount() == 2);
    CHECK(c.ngCount() == 1);
    CHECK(c.total() == 3);
    CHECK(c.yieldPercent() > 66.6 && c.yieldPercent() < 66.7);
}

static void testOeeMath() {
    auto& c = OeeCounter::instance();
    c.reset();
    c.setPlannedSeconds(100);
    c.addRunSeconds(50);
    c.addRunSeconds(50);
    c.recordOk(); c.recordOk(); c.recordOk(); c.recordOk();
    c.recordNg();
    CHECK(c.availability() == 100.0);
    CHECK(c.performance() < 13.0 && c.performance() > 12.0);
    CHECK(c.quality() == 80.0);
    CHECK(c.oee() < 11.0 && c.oee() > 9.0);
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    (void)argv;
    testInitialState();
    testCounters();
    testOeeMath();
    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: OeeCounter passed all checks\n");
    return 0;
}
