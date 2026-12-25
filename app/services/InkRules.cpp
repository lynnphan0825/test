#include "InkRules.h"

#include <QVector>

#include <algorithm>
#include <cmath>

namespace {

QImage toGray(const QImage& src) {
    if (src.format() == QImage::Format_Grayscale8) return src;
    return src.convertToFormat(QImage::Format_Grayscale8);
}

// 3x3 box blur with clamped edges, integer arithmetic (sum/9). Required before
// thresholding: the sensor noise and the board texture are strong enough that a
// plain Otsu on the raw crop returns a bounding box covering the whole ROI.
QImage blur3x3(const QImage& gray) {
    const int w = gray.width();
    const int h = gray.height();
    QImage out(w, h, QImage::Format_Grayscale8);
    for (int y = 0; y < h; ++y) {
        const int y0 = (y > 0) ? y - 1 : 0;
        const int y2 = (y + 1 < h) ? y + 1 : h - 1;
        const uchar* r0 = gray.constScanLine(y0);
        const uchar* r1 = gray.constScanLine(y);
        const uchar* r2 = gray.constScanLine(y2);
        uchar* d = out.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const int x0 = (x > 0) ? x - 1 : 0;
            const int x2 = (x + 1 < w) ? x + 1 : w - 1;
            const int sum = r0[x0] + r0[x] + r0[x2]
                          + r1[x0] + r1[x] + r1[x2]
                          + r2[x0] + r2[x] + r2[x2];
            d[x] = static_cast<uchar>(sum / 9);
        }
    }
    return out;
}

// Otsu threshold, 256-bin histogram. When several thresholds share the maximum
// between-class variance (any two-level image does: every t between the two levels
// scores the same) the middle of that plateau is returned. Picking the lowest one
// would bias every threshold towards the bright class and make brightRatio() report
// 1.0 on a half bright image. Real sensor histograms have a single maximiser, so
// this tie-break never moves the threshold on a real frame.
int otsuThreshold(const QImage& gray) {
    const int w = gray.width();
    const int h = gray.height();
    if (w <= 0 || h <= 0) return 128;

    qint64 hist[256] = { 0 };
    for (int y = 0; y < h; ++y) {
        const uchar* line = gray.constScanLine(y);
        for (int x = 0; x < w; ++x) ++hist[line[x]];
    }

    const double total = static_cast<double>(w) * h;
    double sumAll = 0.0;
    for (int i = 0; i < 256; ++i) sumAll += static_cast<double>(i) * hist[i];

    double sumB = 0.0;
    double wB = 0.0;
    double best = -1.0;
    int lo = 128;
    int hi = 128;
    for (int i = 0; i < 256; ++i) {
        wB += static_cast<double>(hist[i]);
        if (wB <= 0.0) continue;
        const double wF = total - wB;
        if (wF <= 0.0) break;
        sumB += static_cast<double>(i) * hist[i];
        const double mB = sumB / wB;
        const double mF = (sumAll - sumB) / wF;
        const double diff = mB - mF;
        const double var = wB * wF * diff * diff;
        const double tol = (best > 0.0) ? best * 1e-9 : 0.0;
        if (var > best + tol) {
            best = var;
            lo = i;
            hi = i;
        } else if (var >= best - tol) {
            if (var > best) best = var;
            hi = i;
        }
    }
    return lo + (hi - lo) / 2;
}

}  // namespace

double brightRatio(const QImage& img) {
    if (img.isNull()) return 0.0;
    const QImage gray = toGray(img);
    const int w = gray.width();
    const int h = gray.height();
    if (w <= 0 || h <= 0) return 0.0;

    const int t = otsuThreshold(gray);
    qint64 bright = 0;
    for (int y = 0; y < h; ++y) {
        const uchar* line = gray.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            if (line[x] >= t) ++bright;
        }
    }
    return static_cast<double>(bright) / (static_cast<double>(w) * h);
}

SerialGeometry analyzeSerialGeometry(const QImage& roi, int minMarginPx, double minInkRatio,
                                    double refInkRatio, int refInkWidth) {
    SerialGeometry g;
    if (roi.isNull() || roi.width() <= 0 || roi.height() <= 0) {
        g.problems << QStringLiteral("SERIAL_NOT_PRINTED");
        return g;
    }

    const QImage blurred = blur3x3(toGray(roi));
    const int w = blurred.width();
    const int h = blurred.height();
    const int t = otsuThreshold(blurred);
    // Ink is well below the threshold: the print is low contrast, so "everything
    // darker than 0.75*t" separates the glyphs without picking up the patch edge.
    const int inkThreshold = static_cast<int>(0.75 * t);

    QVector<int> rowInk(h, 0);
    QVector<int> colInk(w, 0);
    QVector<int> rowBright(h, 0);
    QVector<int> colBright(w, 0);
    qint64 inkPixels = 0;
    for (int y = 0; y < h; ++y) {
        const uchar* line = blurred.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            const int v = line[x];
            if (v < inkThreshold) {
                ++rowInk[y];
                ++colInk[x];
                ++inkPixels;
            }
            if (v >= t) {
                ++rowBright[y];
                ++colBright[x];
            }
        }
    }

    // A row/column only carries ink when enough of it is dark: single noisy pixels
    // must not stretch the bounding box. A row can hold at most `w` ink pixels and a
    // column at most `h`, so the scale factor follows the extent each one spans.
    const int rowMin = qMax(3, w / 30);
    const int colMin = qMax(3, h / 30);

    int inkX0 = w, inkX1 = -1, inkY0 = h, inkY1 = -1;
    for (int x = 0; x < w; ++x) {
        if (colInk[x] >= colMin) {
            if (x < inkX0) inkX0 = x;
            inkX1 = x;
        }
    }
    for (int y = 0; y < h; ++y) {
        if (rowInk[y] >= rowMin) {
            if (y < inkY0) inkY0 = y;
            inkY1 = y;
        }
    }
    if (inkX1 < 0 || inkY1 < 0) {
        g.problems << QStringLiteral("SERIAL_NOT_PRINTED");
        g.inkRatio = 0.0;
        g.patchFound = false;
        return g;
    }
    g.inkRect = QRect(QPoint(inkX0, inkY0), QPoint(inkX1, inkY1));

    // The white patch: rows/columns that are bright almost everywhere. The common
    // case is that the ROI already sits inside the pill, so no such frame exists
    // and the ROI itself is the patch - that is not an error.
    int px0 = w, px1 = -1, py0 = h, py1 = -1;
    const int brightRowMin = static_cast<int>(0.8 * w);
    const int brightColMin = static_cast<int>(0.8 * h);
    for (int x = 0; x < w; ++x) {
        if (colBright[x] >= brightColMin) {
            if (x < px0) px0 = x;
            px1 = x;
        }
    }
    for (int y = 0; y < h; ++y) {
        if (rowBright[y] >= brightRowMin) {
            if (y < py0) py0 = y;
            py1 = y;
        }
    }

    QRect patch = roi.rect();
    bool patchFound = false;
    if (px1 >= 0 && py1 >= 0) {
        const QRect candidate(QPoint(px0, py0), QPoint(px1, py1));
        // Only trust a detected patch when it actually contains the ink: a bright
        // band that the ink spills out of would clamp every margin to 0 and flag a
        // correctly printed field.
        if (candidate.contains(g.inkRect)) {
            patch = candidate;
            patchFound = true;
        }
    }
    g.patchRect = patch;
    g.patchFound = patchFound;

    g.marginL = qMax(0, g.inkRect.left() - patch.left());
    g.marginR = qMax(0, patch.right() - g.inkRect.right());
    g.marginT = qMax(0, g.inkRect.top() - patch.top());
    g.marginB = qMax(0, patch.bottom() - g.inkRect.bottom());
    g.minMargin = qMin(qMin(g.marginL, g.marginR), qMin(g.marginT, g.marginB));
    g.inkRatio = static_cast<double>(inkPixels)
                 / (static_cast<double>(patch.width()) * patch.height());

    if (minInkRatio > 0.0 && g.inkRatio < minInkRatio) {
        g.problems << QStringLiteral("SERIAL_NOT_PRINTED");
    }
    // Faint or partly missing print carries less ink and yields a narrower ink
    // block. Report that instead of an offset measured against a block that is
    // itself truncated, so the operator fixes the printer, not the fixture.
    const bool tooLittleInk =
        (refInkRatio > 0.0 && g.inkRatio < 0.6 * refInkRatio) ||
        (refInkWidth > 0 && g.inkRect.width() * 100 < 85 * refInkWidth);
    if (tooLittleInk) {
        g.problems << QStringLiteral("SERIAL_PARTIAL");
    } else if (minMarginPx > 0 && g.minMargin < minMarginPx) {
        g.problems << QStringLiteral("SERIAL_OFFSET");
    }
    return g;
}

TextBlockInk analyzeTextBlockInk(const QImage& darkOnLight, const QVector<TextLineBand>& bands,
                                 double minInkRatio, double refInkRatio, double faintInkFactor) {
    TextBlockInk out;
    out.bandCount = bands.size();
    if (darkOnLight.isNull() || bands.isEmpty()) {
        if (minInkRatio > 0.0) out.problems << QStringLiteral("TEXT_NOT_PRINTED");
        return out;
    }
    const QImage gray = toGray(darkOnLight);
    const int w = gray.width();
    const int h = gray.height();
    if (w <= 0 || h <= 0) return out;

    int hist[256] = { 0 };
    for (int y = 0; y < h; ++y) {
        const uchar* line = gray.constScanLine(y);
        for (int x = 0; x < w; ++x) ++hist[line[x]];
    }
    const double p2 = histogramPercentile(hist, w * h, 2.0);
    const double p50 = histogramPercentile(hist, w * h, 50.0);
    const double tightThr = p2 + 0.22 * (p50 - p2);

    qint64 bandPixels = 0;
    qint64 inkPixels = 0;
    for (const TextLineBand& b : bands) {
        const int y0 = std::max(0, b.y0);
        const int y1 = std::min(h, b.y1);
        if (y1 <= y0) continue;
        bandPixels += static_cast<qint64>(y1 - y0) * w;
        for (int y = y0; y < y1; ++y) {
            const uchar* line = gray.constScanLine(y);
            for (int x = 0; x < w; ++x) {
                if (static_cast<double>(line[x]) < tightThr) ++inkPixels;
            }
        }
    }
    out.inkRatio = bandPixels > 0 ? static_cast<double>(inkPixels) / static_cast<double>(bandPixels)
                                  : 0.0;

    if (minInkRatio > 0.0 && out.inkRatio < minInkRatio) {
        out.problems << QStringLiteral("TEXT_NOT_PRINTED");
    }
    if (refInkRatio > 0.0 && faintInkFactor > 0.0) {
        const double limit = faintInkFactor * refInkRatio;
        if (out.inkRatio < limit) {
            out.problems << QStringLiteral("TEXT_FAINT (inkRatio=%1 < %2)")
                                .arg(out.inkRatio, 0, 'f', 4)
                                .arg(limit, 0, 'f', 4);
        }
    }
    return out;
}
