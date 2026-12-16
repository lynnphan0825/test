#include "Toast.h"

#include <QApplication>
#include <QEventLoop>
#include <QTimer>
#include <QWidget>

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

static void wait(int ms) {
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

// Toasts that are still on screen for this host.
static int liveToasts(QWidget* host) {
    int n = 0;
    for (Toast* t : host->findChildren<Toast*>(QString(), Qt::FindDirectChildrenOnly)) {
        if (t->isVisible()) ++n;
    }
    return n;
}

static void testExpires() {
    QWidget host;
    host.resize(800, 600);
    host.show();
    wait(20);

    Toast::showMessage(&host, QStringLiteral("hello"), Toast::Severity::Info, 200);
    CHECK(liveToasts(&host) == 1);

    wait(500);
    CHECK(liveToasts(&host) == 0);
}

// Regression: a toast whose parent page is switched away before it expires used
// to stop its timer for good and reappear on the next page visit, staying there.
static void testExpiresAfterParentHideShow() {
    QWidget host;
    host.resize(800, 600);
    host.show();
    wait(20);

    Toast::showMessage(&host, QStringLiteral("paused"), Toast::Severity::Warning, 600);
    CHECK(liveToasts(&host) == 1);

    wait(150);
    host.hide();          // page switched away
    wait(100);
    host.show();          // page switched back
    wait(20);
    CHECK(liveToasts(&host) == 1);   // it is shown again...

    wait(900);                       // ...and must still expire
    CHECK(liveToasts(&host) == 0);
}

static void testNewToastReplacesOldOne() {
    QWidget host;
    host.resize(800, 600);
    host.show();
    wait(20);

    Toast::showMessage(&host, QStringLiteral("first"), Toast::Severity::Info, 5000);
    Toast::showMessage(&host, QStringLiteral("second"), Toast::Severity::Success, 5000);
    wait(50);
    CHECK(liveToasts(&host) == 1);
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);

    testExpires();
    testExpiresAfterParentHideShow();
    testNewToastReplacesOldOne();

    if (fail == 0) std::printf("toast: all checks passed\n");
    return fail == 0 ? 0 : 1;
}
