#include "ITemplateMatcher.h"

#include <QImage>
#include <QtMath>

#include "AppLogger.h"

namespace {

// Qt-only normalized cross-correlation template matcher. No external libs.
// Score = sum((roi-muR)*(tmpl-muT)) / sqrt(sum((roi-muR)^2) * sum((tmpl-muT)^2))
// Range: -1..+1, mapped to 0..1 by (score+1)/2.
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
    RoiResult computeNcc(const QString& name, const QImage& roi,
                         const QImage& tmpl, const RoiDef& def) {
        RoiResult r;
        r.name = name;
        r.type = QStringLiteral("logo");

        if (roi.size() != tmpl.size()) {
            // Resize ROI to template size for direct comparison.
            QImage roiResized = roi.scaled(tmpl.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            return computeNccRaw(name, roiResized, tmpl, def);
        }
        return computeNccRaw(name, roi, tmpl, def);
    }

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
