#include "ITemplateMatcher.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QRect>
#include <QTemporaryDir>

#include <cmath>
#include <cstdio>
#include <memory>

// Exercises the sliding search of the Qt template matcher: the ROI is larger than
// the template, so the matcher has to slide instead of rescaling, and it has to
// report where the peak landed.
static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

namespace {

QImage makeBlank(int w, int h, int bg) {
    QImage img(w, h, QImage::Format_Grayscale8);
    for (int y = 0; y < h; ++y) {
        uchar* line = img.scanLine(y);
        for (int x = 0; x < w; ++x) line[x] = static_cast<uchar>(bg);
    }
    return img;
}

// Deterministic "printed" pattern: blurred pseudo noise. A real logo has structure
// at several scales, so the correlation surface is smooth and coarse-to-fine can
// track it; per-pixel white noise would only correlate at the exact offset.
QImage makePattern(int w, int h, quint32 seed, int lo, int hi) {
    QImage noise(w, h, QImage::Format_Grayscale8);
    quint32 s = seed ? seed : 1u;
    const int span = hi - lo + 1;
    for (int y = 0; y < h; ++y) {
        uchar* line = noise.scanLine(y);
        for (int x = 0; x < w; ++x) {
            s = s * 1664525u + 1013904223u;
            line[x] = static_cast<uchar>(lo + ((s >> 16) % static_cast<quint32>(span)));
        }
    }
    // Two 5x5 box passes: keeps the values inside [lo,hi] and makes neighbouring
    // offsets correlate again.
    QImage img = noise;
    for (int pass = 0; pass < 2; ++pass) {
        QImage out(w, h, QImage::Format_Grayscale8);
        for (int y = 0; y < h; ++y) {
            uchar* d = out.scanLine(y);
            for (int x = 0; x < w; ++x) {
                int sum = 0;
                int count = 0;
                for (int dy = -2; dy <= 2; ++dy) {
                    const int yy = qBound(0, y + dy, h - 1);
                    const uchar* row = noise.constScanLine(yy);
                    for (int dx = -2; dx <= 2; ++dx) {
                        const int xx = qBound(0, x + dx, w - 1);
                        sum += row[xx];
                        ++count;
                    }
                }
                d[x] = static_cast<uchar>(sum / count);
            }
        }
        noise = out;
        img = out;
    }
    return img;
}

void paste(QImage& dst, const QImage& src, int ox, int oy) {
    for (int y = 0; y < src.height(); ++y) {
        const uchar* s = src.constScanLine(y);
        uchar* d = dst.scanLine(oy + y);
        for (int x = 0; x < src.width(); ++x) d[ox + x] = s[x];
    }
}

QString saveTemplate(const QTemporaryDir& tmp, const QImage& tmpl, const QString& name) {
    const QString path = tmp.filePath(name);
    if (!tmpl.save(path, "PNG")) {
        std::fprintf(stderr, "FAIL cannot write template %s\n", qPrintable(path));
        ++fail;
        return {};
    }
    return path;
}

// 100x100 ROI, 40x40 print pasted at (30,25): the peak centre is 5 px above the ROI
// centre, so the reported offset has to be (0,-5).
void testSlidingSearchFindsPeak(std::unique_ptr<ITemplateMatcher>& matcher, const QTemporaryDir& tmp) {
    const QImage tmpl = makePattern(40, 40, 12345u, 60, 200);
    QImage roi = makeBlank(100, 100, 90);
    paste(roi, tmpl, 30, 25);

    RoiDef def;
    def.name = QStringLiteral("logo_test");
    def.type = QStringLiteral("logo");
    def.templatePath = saveTemplate(tmp, tmpl, QStringLiteral("peak.png"));
    def.matchThreshold = 0.85;

    const RoiResult r = matcher->match(def.name, roi, def);
    std::fprintf(stderr, "slide: score=%.4f peakValid=%d dx=%d dy=%d pass=%d error=[%s]\n",
                 r.score, int(r.matchPeakValid), r.matchDx, r.matchDy, int(r.pass),
                 qPrintable(r.error));

    CHECK(r.error.isEmpty());
    CHECK(r.matchPeakValid);
    CHECK(r.score >= 0.98);
    // Expected centre offset: (30 + 40/2) - 100/2 = 0, (25 + 40/2) - 100/2 = -5.
    CHECK(std::abs(r.matchDx - 0) <= 2);
    CHECK(std::abs(r.matchDy - (-5)) <= 2);
    CHECK(r.pass);
}

// ROI == template: the fast path, no search, but the score must still be perfect.
void testIdenticalRoiAndTemplate(std::unique_ptr<ITemplateMatcher>& matcher, const QTemporaryDir& tmp) {
    const QImage tmpl = makePattern(40, 40, 999u, 40, 220);
    RoiDef def;
    def.name = QStringLiteral("logo_same");
    def.type = QStringLiteral("logo");
    def.templatePath = saveTemplate(tmp, tmpl, QStringLiteral("same.png"));
    def.matchThreshold = 0.85;

    const RoiResult r = matcher->match(def.name, tmpl, def);
    std::fprintf(stderr, "identical: score=%.6f peakValid=%d pass=%d\n",
                 r.score, int(r.matchPeakValid), int(r.pass));

    CHECK(r.error.isEmpty());
    CHECK(r.score >= 0.9999);
    CHECK(r.pass);
    CHECK(!r.matchPeakValid);  // direct comparison, nothing was slid
}

// A ROI smaller than the template can never be searched: never rescale silently.
void testTemplateLargerThanRoi(std::unique_ptr<ITemplateMatcher>& matcher, const QTemporaryDir& tmp) {
    const QImage tmpl = makePattern(40, 40, 777u, 40, 220);
    RoiDef def;
    def.name = QStringLiteral("logo_big");
    def.type = QStringLiteral("logo");
    def.templatePath = saveTemplate(tmp, tmpl, QStringLiteral("big.png"));

    const RoiResult r = matcher->match(def.name, makeBlank(30, 30, 128), def);
    std::fprintf(stderr, "template larger: error=[%s] pass=%d\n",
                 qPrintable(r.error), int(r.pass));

    CHECK(r.error == QStringLiteral("template larger than ROI"));
    CHECK(!r.pass);
}

// Same size ratio as the production logo_1 ROI (890x400 ROI, 849x364 template): the
// search has to stay inside the inspection cycle time.
void testLargeRoiTiming(std::unique_ptr<ITemplateMatcher>& matcher, const QTemporaryDir& tmp) {
    const QImage tmpl = makePattern(849, 364, 4242u, 40, 220);
    QImage roi = makeBlank(890, 400, 120);
    paste(roi, tmpl, 20, 18);

    RoiDef def;
    def.name = QStringLiteral("logo_timing");
    def.type = QStringLiteral("logo");
    def.templatePath = saveTemplate(tmp, tmpl, QStringLiteral("large.png"));
    def.matchThreshold = 0.85;

    QElapsedTimer t;
    t.start();
    const RoiResult r = matcher->match(def.name, roi, def);
    const qint64 elapsed = t.elapsed();

    std::fprintf(stderr, "large: elapsed=%lld ms score=%.4f dx=%d dy=%d\n",
                 elapsed, r.score, r.matchDx, r.matchDy);

    CHECK(r.error.isEmpty());
    CHECK(r.matchPeakValid);
    CHECK(r.score >= 0.98);
    CHECK(std::abs(r.matchDx - (-1)) <= 2);   // (20 + 849/2) - 890/2 = -1
    CHECK(std::abs(r.matchDy - 0) <= 2);      // (18 + 364/2) - 400/2 = 0
    // Pathological-regression guard only; the real budget is measured, not asserted.
    CHECK(elapsed < 5000);
}

}  // namespace

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);

    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    if (!tmp.isValid()) {
        std::fprintf(stderr, "FAILED: no temporary directory\n");
        return 1;
    }

    std::unique_ptr<ITemplateMatcher> matcher = createTemplateMatcher();
    CHECK(matcher != nullptr);
    if (!matcher) {
        std::fprintf(stderr, "FAILED: matcher unavailable\n");
        return 1;
    }

    testSlidingSearchFindsPeak(matcher, tmp);
    testIdenticalRoiAndTemplate(matcher, tmp);
    testTemplateLargerThanRoi(matcher, tmp);
    testLargeRoiTiming(matcher, tmp);

    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: QtTemplateMatcher passed all checks\n");
    return 0;
}
