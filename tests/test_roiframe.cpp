#include "Recipe.h"

#include <QCoreApplication>

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

static void testTranslateToFullFrame() {
    // 60 % centred crop of the 5472x3648 sensor is 3280x2188: half delta = 1096, 730.
    const QSize ref(3280, 2188);
    const QSize full(5472, 3648);

    const QRect text = translateRectToFrame(ref, full, QRect(1100, 1100, 670, 500));
    CHECK(text == QRect(2196, 1830, 670, 500));

    const QRect serial = translateRectToFrame(ref, full, QRect(1265, 1680, 720, 180));
    CHECK(serial == QRect(2361, 2410, 720, 180));

    const QRect logo2 = translateRectToFrame(ref, full, QRect(1790, 1290, 310, 300));
    CHECK(logo2 == QRect(2886, 2020, 310, 300));

    // Width/height must stay untouched: only the origin moves.
    CHECK(text.size() == QSize(670, 500));
}

static void testTranslateTo80Percent() {
    const QSize ref(3280, 2188);
    const QSize crop80(4378, 2918); // dx = 549, dy = 365
    const QRect r = translateRectToFrame(ref, crop80, QRect(1100, 1100, 670, 500));
    CHECK(r == QRect(1649, 1465, 670, 500));
}

static void testNoOpCases() {
    const QRect r(1100, 1100, 670, 500);
    CHECK(translateRectToFrame(QSize(3280, 2188), QSize(3280, 2188), r) == r);
    CHECK(translateRectToFrame(QSize(), QSize(5472, 3648), r) == r);
    CHECK(translateRectToFrame(QSize(3280, 2188), QSize(), r) == r);
}

static void testRoundTrip() {
    const QSize ref(3280, 2188);
    const QSize full(5472, 3648);
    const QRect r(1265, 1680, 720, 180);
    const QRect there = translateRectToFrame(ref, full, r);
    const QRect back = translateRectToFrame(full, ref, there);
    CHECK(back == r);
}

static void testRoisAndOutsideNames() {
    QVector<RoiDef> rois;
    RoiDef a; a.name = "textBlock"; a.enabled = true; a.roi = QRect(1100, 1100, 670, 500);
    RoiDef b; b.name = "serialId"; b.enabled = true; b.roi = QRect(1265, 1680, 720, 180);
    RoiDef edge; edge.name = "edge_on"; edge.enabled = true; edge.roi = QRect(2600, 100, 670, 500);
    RoiDef edgeOff; edgeOff.name = "edge_off"; edgeOff.enabled = false; edgeOff.roi = QRect(2600, 100, 670, 500);
    rois << a << b << edge << edgeOff;

    // Full frame: everything fits (edge ROI maps to x=3696, 3696+670 <= 5472).
    QVector<RoiDef> full = rois;
    QStringList outside = translateRoisToFrame(QSize(3280, 2188), QSize(5472, 3648), full);
    CHECK(outside.isEmpty());
    CHECK(full.at(0).roi == QRect(2196, 1830, 670, 500));
    CHECK(full.at(3).roi == QRect(3696, 830, 670, 500)); // disabled still translated

    // Smaller frame (2900x2188: dx=-190, dy=0): the edge ROI no longer fits, and
    // only enabled names are reported.
    QVector<RoiDef> small = rois;
    outside = translateRoisToFrame(QSize(3280, 2188), QSize(2900, 2188), small);
    CHECK(outside == QStringList{ QStringLiteral("edge_on") });
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    (void)app;
    testTranslateToFullFrame();
    testTranslateTo80Percent();
    testNoOpCases();
    testRoundTrip();
    testRoisAndOutsideNames();
    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: Recipe ROI frame translation passed all checks\n");
    return 0;
}
