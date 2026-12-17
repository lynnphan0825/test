#include "ITemplateMatcher.h"

#include <QImage>
#include <QtMath>

#include <cmath>

#include "AppLogger.h"

namespace {

// Qt-only normalized cross-correlation template matcher. No external libs.
// Score = sum((roi-muR)*(tmpl-muT)) / sqrt(sum((roi-muR)^2) * sum((tmpl-muT)^2))
// Range: -1..+1, mapped to 0..1 by (score+1)/2.
//
// The ROI is normally larger than the template (an operator draws a generous box
// around the print), so the matcher slides the template inside the ROI instead of
// rescaling the ROI: rescaling distorts the glyphs and a perfectly printed logo
// only scored 0.98/0.82 that way. The search is coarse-to-fine: every `stride`
// pixel, then a stride-1 square around the coarse winner.
class QtTemplateMatcher final : public ITemplateMatcher {
public:
    QString name() const override { return QStringLiteral("QtTemplateMatcher"); }

    RoiResult match(const QString& name, const QImage& roi, const RoiDef& def) override {
        RoiResult r;
        r.name = name;
        r.type = QStringLiteral("logo");
        if (def.templatePath.isEmpty()) {
            r.error = QStringLiteral("no templatePath in recipe");
            return r;
        }
        QImage tmpl;
        if (!tmpl.load(def.templatePath)) {
            r.error = QStringLiteral("cannot load template: %1").arg(def.templatePath);
            return r;
        }
        if (tmpl.format() != QImage::Format_Grayscale8) {
            tmpl = tmpl.convertToFormat(QImage::Format_Grayscale8);
        }
        if (roi.format() != QImage::Format_Grayscale8) {
            const QImage gray = roi.convertToFormat(QImage::Format_Grayscale8);
            return computeNcc(name, gray, tmpl, def);
        }
        return computeNcc(name, roi, tmpl, def);
    }

private:
    // Template statistics that do not depend on the window: the mean and the
    // energy sum((t-muT)^2). Computed once per match() call.
    struct TemplateStats {
        int    w = 0;
        int    h = 0;
        int    n = 0;
        double mean = 0.0;
        double energy = 0.0;
    };

    static TemplateStats templateStats(const QImage& tmpl) {
        TemplateStats s;
        s.w = tmpl.width();
        s.h = tmpl.height();
        s.n = s.w * s.h;
        if (s.n <= 0) return s;
        double sum = 0.0;
        for (int y = 0; y < s.h; ++y) {
            const uchar* pt = tmpl.constScanLine(y);
            for (int x = 0; x < s.w; ++x) sum += pt[x];
        }
        s.mean = sum / s.n;
        double energy = 0.0;
        for (int y = 0; y < s.h; ++y) {
            const uchar* pt = tmpl.constScanLine(y);
            for (int x = 0; x < s.w; ++x) {
                const double b = pt[x] - s.mean;
                energy += b * b;
            }
        }
        s.energy = energy;
        return s;
    }

    // NCC of the template against the window whose top-left corner is (ox, oy).
    // Same formula as computeNccRaw (window mean, (ncc+1)/2 mapping); the sums go
    // through integer accumulators so the sliding search stays cheap and exact.
    static double nccAt(const QImage& roi, const QImage& tmpl,
                        const TemplateStats& ts, int ox, int oy) {
        const int tw = ts.w;
        const int th = ts.h;
        qint64 sumR = 0;
        qint64 sumR2 = 0;
        qint64 sumRT = 0;
        for (int y = 0; y < th; ++y) {
            const uchar* pr = roi.constScanLine(oy + y) + ox;
            const uchar* pt = tmpl.constScanLine(y);
            for (int x = 0; x < tw; ++x) {
                const qint64 a = pr[x];
                sumR += a;
                sumR2 += a * a;
                sumRT += a * pt[x];
            }
        }
        const double n = ts.n;
        const double muR = sumR / n;
        const double num = sumRT - n * muR * ts.mean;
        const double denR = sumR2 - n * muR * muR;
        const double denom = std::sqrt(denR * ts.energy);
        double ncc = (denom > 0.0) ? (num / denom) : 0.0;
        if (ncc > 1.0) ncc = 1.0;
        if (ncc < -1.0) ncc = -1.0;
        return (ncc + 1.0) * 0.5;
    }

    RoiResult computeNcc(const QString& name, const QImage& roi,
                         const QImage& tmpl, const RoiDef& def) {
        RoiResult r;
        r.name = name;
        r.type = QStringLiteral("logo");

        if (roi.width() < tmpl.width() || roi.height() < tmpl.height()) {
            // Never rescale: a smaller ROI cannot be searched and a rescale would
            // silently turn a print defect into a plausible score.
            r.error = QStringLiteral("template larger than ROI");
            r.pass = false;
            return r;
        }
        if (roi.size() == tmpl.size()) {
            // Fast path: nothing to slide.
            return computeNccRaw(name, roi, tmpl, def);
        }
        return searchNcc(name, roi, tmpl, def);
    }

    RoiResult searchNcc(const QString& name, const QImage& roi,
                        const QImage& tmpl, const RoiDef& def) {
        RoiResult r;
        r.name = name;
        r.type = QStringLiteral("logo");

        const int maxDx = roi.width() - tmpl.width();
        const int maxDy = roi.height() - tmpl.height();
        const TemplateStats ts = templateStats(tmpl);
        if (ts.n <= 0 || ts.energy <= 0.0) {
            r.error = QStringLiteral("template is uniform");
            r.pass = false;
            return r;
        }

        const int stride = (qMax(maxDx, maxDy) > 16) ? 4 : 1;
        double best = -1.0;
        int bestX = 0;
        int bestY = 0;

        for (int oy = 0; oy <= maxDy; oy += stride) {
            for (int ox = 0; ox <= maxDx; ox += stride) {
                const double s = nccAt(roi, tmpl, ts, ox, oy);
                if (s > best) { best = s; bestX = ox; bestY = oy; }
            }
        }
        // The coarse grid stops short of the far edges when the slack is not a
        // multiple of the stride, so make sure the extremes are still visited.
        for (int ox = (maxDx / stride) * stride; ox <= maxDx; ++ox) {
            for (int oy = 0; oy <= maxDy; oy += stride) {
                const double s = nccAt(roi, tmpl, ts, ox, oy);
                if (s > best) { best = s; bestX = ox; bestY = oy; }
            }
        }
        for (int oy = (maxDy / stride) * stride; oy <= maxDy; ++oy) {
            for (int ox = 0; ox <= maxDx; ox += stride) {
                const double s = nccAt(roi, tmpl, ts, ox, oy);
                if (s > best) { best = s; bestX = ox; bestY = oy; }
            }
        }

        // Refine at stride 1 inside a (2*stride+1) square: the coarse winner can be
        // up to stride px away from the true peak in each direction.
        const int x0 = qMax(0, bestX - stride);
        const int x1 = qMin(maxDx, bestX + stride);
        const int y0 = qMax(0, bestY - stride);
        const int y1 = qMin(maxDy, bestY + stride);
        for (int oy = y0; oy <= y1; ++oy) {
            for (int ox = x0; ox <= x1; ++ox) {
                const double s = nccAt(roi, tmpl, ts, ox, oy);
                if (s > best) { best = s; bestX = ox; bestY = oy; }
            }
        }

        r.score = best;
        r.pass = best >= def.matchThreshold;
        r.matchPeakValid = true;
        r.matchDx = (bestX + tmpl.width() / 2) - roi.width() / 2;
        r.matchDy = (bestY + tmpl.height() / 2) - roi.height() / 2;
        return r;
    }

    // Direct comparison for the ROI == template case (unchanged behaviour).
    RoiResult computeNccRaw(const QString& name, const QImage& roi,
                            const QImage& tmpl, const RoiDef& def) {
        RoiResult r;
        r.name = name;
        r.type = QStringLiteral("logo");
        const int w = roi.width();
        const int h = roi.height();
        if (w == 0 || h == 0) {
            r.error = QStringLiteral("empty ROI");
            return r;
        }

        const int n = w * h;
        // Compute means
        double sumR = 0.0, sumT = 0.0;
        for (int y = 0; y < h; ++y) {
            const uchar* pr = roi.constScanLine(y);
            const uchar* pt = tmpl.constScanLine(y);
            for (int x = 0; x < w; ++x) {
                sumR += pr[x];
                sumT += pt[x];
            }
        }
        const double muR = sumR / n;
        const double muT = sumT / n;

        // Compute numerator and denominators.
        double num = 0.0, denR = 0.0, denT = 0.0;
        for (int y = 0; y < h; ++y) {
            const uchar* pr = roi.constScanLine(y);
            const uchar* pt = tmpl.constScanLine(y);
            for (int x = 0; x < w; ++x) {
                const double a = pr[x] - muR;
                const double b = pt[x] - muT;
                num += a * b;
                denR += a * a;
                denT += b * b;
            }
        }
        const double denom = std::sqrt(denR * denT);
        double ncc = (denom > 0.0) ? (num / denom) : 0.0;
        // Map [-1,1] -> [0,1]
        const double score01 = (ncc + 1.0) * 0.5;
        r.score = score01;
        r.pass = score01 >= def.matchThreshold;
        return r;
    }
};

}

std::unique_ptr<ITemplateMatcher> createTemplateMatcher() {
    AppLogger::instance().info(QStringLiteral("[Match] using QtTemplateMatcher"));
    return std::make_unique<QtTemplateMatcher>();
}
