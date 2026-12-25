#include "OcrPreprocess.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace {

void buildHist(const QImage& gray, int hist[256]) {
    std::memset(hist, 0, sizeof(int) * 256);
    const int w = gray.width();
    const int h = gray.height();
    for (int y = 0; y < h; ++y) {
        const uchar* line = gray.constScanLine(y);
        for (int x = 0; x < w; ++x) hist[line[x]]++;
    }
}

double sortedValueAt(const int hist[256], qint64 k) {
    qint64 acc = 0;
    for (int v = 0; v < 256; ++v) {
        acc += hist[v];
        if (k < acc) return static_cast<double>(v);
    }
    return 255.0;
}

struct Tap {
    int idx;
    float w;
};

// Fractional coverage of every source index by each destination index: a box
// filter (the equivalent of cv2.INTER_AREA) for downscaling.
QVector<QVector<Tap>> buildTaps(int srcCount, int dstCount) {
    QVector<QVector<Tap>> taps(dstCount);
    const double step = static_cast<double>(srcCount) / static_cast<double>(dstCount);
    for (int i = 0; i < dstCount; ++i) {
        const double a = i * step;
        const double b = (i + 1) * step;
        const int j0 = static_cast<int>(std::floor(a));
        const int j1 = std::min(srcCount - 1, static_cast<int>(std::ceil(b)) - 1);
        for (int j = j0; j <= j1; ++j) {
            const double overlap = std::min(b, static_cast<double>(j + 1)) - std::max(a, static_cast<double>(j));
            if (overlap > 0.0) taps[i].push_back({ j, static_cast<float>(overlap / step) });
        }
    }
    return taps;
}

QImage resampleArea(const QImage& g, int nw, int nh) {
    const int w = g.width();
    const int h = g.height();
    const auto tx = buildTaps(w, nw);
    const auto ty = buildTaps(h, nh);

    std::vector<float> horiz(static_cast<size_t>(h) * nw, 0.0f);
    for (int y = 0; y < h; ++y) {
        const uchar* s = g.constScanLine(y);
        for (int dx = 0; dx < nw; ++dx) {
            float acc = 0.0f;
            for (const Tap& t : tx[dx]) acc += t.w * static_cast<float>(s[t.idx]);
            horiz[static_cast<size_t>(y) * nw + dx] = acc;
        }
    }

    QImage out(nw, nh, QImage::Format_Grayscale8);
    for (int dy = 0; dy < nh; ++dy) {
        uchar* d = out.scanLine(dy);
        for (int dx = 0; dx < nw; ++dx) {
            float acc = 0.0f;
            for (const Tap& t : ty[dy]) acc += t.w * horiz[static_cast<size_t>(t.idx) * nw + dx];
            d[dx] = static_cast<uchar>(std::clamp(static_cast<int>(std::lround(acc)), 0, 255));
        }
    }
    return out;
}

} // namespace

QImage toGray8(const QImage& src) {
    if (src.isNull()) return {};
    if (src.format() == QImage::Format_Grayscale8) return src;
    return src.convertToFormat(QImage::Format_Grayscale8);
}

QImage normalizePolarity(const QImage& gray, bool invert) {
    if (gray.isNull()) return {};
    const QImage g = toGray8(gray);
    if (!invert) return g;
    const int w = g.width();
    const int h = g.height();
    QImage out(w, h, QImage::Format_Grayscale8);
    for (int y = 0; y < h; ++y) {
        const uchar* s = g.constScanLine(y);
        uchar* d = out.scanLine(y);
        for (int x = 0; x < w; ++x) d[x] = static_cast<uchar>(255 - s[x]);
    }
    return out;
}

QImage medianBlur(const QImage& gray, int kernel) {
    if (gray.isNull()) return {};
    const QImage g = toGray8(gray);
    if (kernel != 3 && kernel != 5) return g;
    const int w = g.width();
    const int h = g.height();
    if (w <= 0 || h <= 0) return g;
    const int r = kernel / 2;
    QImage out(w, h, QImage::Format_Grayscale8);
    uchar buf[25];
    for (int y = 0; y < h; ++y) {
        uchar* d = out.scanLine(y);
        for (int x = 0; x < w; ++x) {
            int n = 0;
            for (int dy = -r; dy <= r; ++dy) {
                const int yy = std::clamp(y + dy, 0, h - 1);
                const uchar* s = g.constScanLine(yy);
                for (int dx = -r; dx <= r; ++dx) {
                    const int xx = std::clamp(x + dx, 0, w - 1);
                    buf[n++] = s[xx];
                }
            }
            for (int i = 1; i < n; ++i) {
                const uchar v = buf[i];
                int j = i - 1;
                while (j >= 0 && buf[j] > v) {
                    buf[j + 1] = buf[j];
                    --j;
                }
                buf[j + 1] = v;
            }
            d[x] = buf[n / 2];
        }
    }
    return out;
}

double histogramPercentile(const int hist[256], int total, double percentile) {
    if (total <= 0) return 0.0;
    const double rank = std::clamp(percentile, 0.0, 100.0) / 100.0 * static_cast<double>(total - 1);
    const qint64 k0 = static_cast<qint64>(std::floor(rank));
    const qint64 k1 = static_cast<qint64>(std::ceil(rank));
    const double v0 = sortedValueAt(hist, k0);
    const double v1 = sortedValueAt(hist, k1);
    return v0 + (v1 - v0) * (rank - static_cast<double>(k0));
}

QVector<TextLineBand> detectLineBands(const QImage& darkOnLight, int mergeGapPx,
                                      int minBandHeight, double minTightFrac) {
    QVector<TextLineBand> result;
    if (darkOnLight.isNull()) return result;
    const QImage g = toGray8(darkOnLight);
    const int w = g.width();
    const int h = g.height();
    if (w <= 0 || h <= 0) return result;

    int hist[256] = { 0 };
    buildHist(g, hist);
    const double p2 = histogramPercentile(hist, w * h, 2.0);
    const double p50 = histogramPercentile(hist, w * h, 50.0);
    const double looseThr = p50 - 0.4 * (p50 - p2);
    const double tightThr = p2 + 0.22 * (p50 - p2);

    std::vector<int> proj(static_cast<size_t>(h), 0);
    for (int y = 0; y < h; ++y) {
        const uchar* s = g.constScanLine(y);
        int c = 0;
        for (int x = 0; x < w; ++x) {
            if (static_cast<double>(s[x]) < looseThr) ++c;
        }
        proj[static_cast<size_t>(y)] = c;
    }

    const double onThr = std::max(2.0, 0.004 * static_cast<double>(w));
    auto smoothed = [&proj, h](int y) -> double {
        double s = static_cast<double>(proj[static_cast<size_t>(y)]);
        if (y - 1 >= 0) s += static_cast<double>(proj[static_cast<size_t>(y - 1)]);
        if (y + 1 < h) s += static_cast<double>(proj[static_cast<size_t>(y + 1)]);
        return s / 3.0;
    };

    QVector<TextLineBand> runs;
    int runStart = -1;
    for (int y = 0; y <= h; ++y) {
        const bool on = (y < h) && (smoothed(y) >= onThr);
        if (on && runStart < 0) {
            runStart = y;
        }
        else if (!on && runStart >= 0) {
            runs.push_back({ runStart, y });
            runStart = -1;
        }
    }

    QVector<TextLineBand> merged;
    for (const TextLineBand& r : runs) {
        if (!merged.isEmpty() && r.y0 - merged.last().y1 <= mergeGapPx) {
            merged.last().y1 = r.y1;
        }
        else {
            merged.push_back(r);
        }
    }

    for (const TextLineBand& b : merged) {
        const int bh = b.y1 - b.y0;
        if (bh <= 0 || bh < minBandHeight) continue;
        qint64 tight = 0;
        for (int y = b.y0; y < b.y1; ++y) {
            const uchar* s = g.constScanLine(y);
            for (int x = 0; x < w; ++x) {
                if (static_cast<double>(s[x]) < tightThr) ++tight;
            }
        }
        const double frac = static_cast<double>(tight) / (static_cast<double>(bh) * w);
        if (frac < minTightFrac) continue;
        result.push_back(b);
    }
    return result;
}

QImage padWithMedian(const QImage& img, int padPx) {
    if (img.isNull()) return {};
    const QImage g = toGray8(img);
    if (padPx <= 0) return g;
    const int w = g.width();
    const int h = g.height();
    if (w <= 0 || h <= 0) return g;

    int hist[256] = { 0 };
    buildHist(g, hist);
    const double med = histogramPercentile(hist, w * h, 50.0);
    const uchar fill = static_cast<uchar>(std::clamp(static_cast<int>(med), 0, 255));

    QImage out(w + 2 * padPx, h + 2 * padPx, QImage::Format_Grayscale8);
    for (int y = 0; y < out.height(); ++y) std::memset(out.scanLine(y), fill, static_cast<size_t>(out.width()));
    for (int y = 0; y < h; ++y) {
        std::memcpy(out.scanLine(y + padPx) + padPx, g.constScanLine(y), static_cast<size_t>(w));
    }
    return out;
}

QImage fitLineImage(const QImage& band, int targetCapPx, int padPx) {
    if (band.isNull()) return {};
    const QImage g = toGray8(band);
    const int h = g.height();
    const int w = g.width();
    if (w <= 0 || h <= 0) return {};

    double scale = static_cast<double>(std::max(1, targetCapPx)) / static_cast<double>(std::max(1, h));
    scale = std::clamp(scale, 0.05, 4.0);
    const int nw = std::max(1, static_cast<int>(std::lround(w * scale)));
    const int nh = std::max(1, static_cast<int>(std::lround(h * scale)));

    QImage resized;
    if (scale < 1.0) {
        resized = resampleArea(g, nw, nh);
    }
    else {
        resized = g.scaled(nw, nh, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                      .convertToFormat(QImage::Format_Grayscale8);
    }
    return padWithMedian(resized, padPx);
}

QString whitelistForLine(const QString& expectedLine, const QString& fallback) {
    if (expectedLine.isEmpty()) return fallback;

    bool hasUpper = false;
    bool hasLower = false;
    bool hasDigit = false;
    QString punct;
    for (const QChar c : expectedLine) {
        if (c.isLetter()) {
            if (c.isUpper()) hasUpper = true;
            else hasLower = true;
        }
        else if (c.isDigit()) {
            hasDigit = true;
        }
        else if (!c.isSpace()) {
            if (!punct.contains(c)) punct.append(c);
        }
    }

    QString wl;
    if (hasUpper) wl += QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZ");
    if (hasLower) wl += QStringLiteral("abcdefghijklmnopqrstuvwxyz");
    if (hasDigit) wl += QStringLiteral("0123456789");
    wl += punct;
    wl += QLatin1Char(' ');
    return wl;
}

int expectedSlotForBand(int centerY, int imageHeight, int expectedCount, int bandCount) {
    if (expectedCount <= 0) return -1;
    if (bandCount == expectedCount) return -1;
    const int h = std::max(1, imageHeight);
    const int slot = centerY * expectedCount / h;
    return std::clamp(slot, 0, expectedCount - 1);
}
