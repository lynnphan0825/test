#include "CycleStats.h"

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

// The InfoPanel shows "last / average" over at most the 50 most recent runs, so
// the window, the ordering and the empty state are the contract under test.
static void testEmpty() {
    CycleStats s;
    CHECK(s.count() == 0);
    CHECK(s.last() == 0);
    CHECK(s.average() == 0.0);
}

static void testFewSamples() {
    CycleStats s;
    s.push(300);
    CHECK(s.count() == 1);
    CHECK(s.last() == 300);
    CHECK(s.average() == 300.0);

    s.push(400);
    s.push(500);
    CHECK(s.count() == 3);
    CHECK(s.last() == 500);
    CHECK(s.average() == 400.0);
}

static void testWindowCapsAt50() {
    CycleStats s;
    for (int i = 1; i <= 60; ++i) s.push(i);
    CHECK(s.count() == CycleStats::kMaxSamples);
    CHECK(s.last() == 60);
    // Only 11..60 remain -> mean 35.5
    CHECK(s.average() > 35.4 && s.average() < 35.6);
}

static void testExactWindowNoWrapYet() {
    CycleStats s;
    for (int i = 1; i <= 50; ++i) s.push(i);
    CHECK(s.count() == 50);
    CHECK(s.last() == 50);
    CHECK(s.average() == 25.5);
}

static void testNegativeIgnoredAndClear() {
    CycleStats s;
    s.push(-5);
    CHECK(s.count() == 0);
    s.push(120);
    s.push(-1);
    CHECK(s.count() == 1);
    CHECK(s.last() == 120);
    s.clear();
    CHECK(s.count() == 0);
    CHECK(s.last() == 0);
    CHECK(s.average() == 0.0);
}

int main() {
    testEmpty();
    testFewSamples();
    testWindowCapsAt50();
    testExactWindowNoWrapYet();
    testNegativeIgnoredAndClear();

    if (fail == 0) std::printf("OK: CycleStats passed all checks\n");
    return fail == 0 ? 0 : 1;
}
