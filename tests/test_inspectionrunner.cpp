#include "InspectionRunner.h"
#include "OeeCounter.h"

#include <QCoreApplication>
#include <QTimer>

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

static void testStartStop() {
    auto& r = InspectionRunner::instance();
    r.stopInspection();
    OeeCounter::instance().reset();
    CHECK(r.state() == InspectionState::Idle);
    QImage frame(640, 480, QImage::Format_Grayscale8);
    frame.fill(0);
    r.startInspection(frame);
    CHECK(r.state() == InspectionState::Capturing);
    r.stopInspection();
    CHECK(r.state() == InspectionState::Idle);
}

static void testForceResult() {
    auto& r = InspectionRunner::instance();
    auto& oee = OeeCounter::instance();
    r.stopInspection();
    oee.reset();

    r.forceResult(true);
    CHECK(r.state() == InspectionState::Pass);
    CHECK(oee.okCount() == 1);
    CHECK(oee.ngCount() == 0);

    r.forceResult(false);
    CHECK(r.state() == InspectionState::Fail);
    CHECK(oee.okCount() == 1);
    CHECK(oee.ngCount() == 1);
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    (void)argv;
    testStartStop();
    testForceResult();
    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: InspectionRunner passed all checks\n");
    return 0;
}
