#include "IInspectionEngine.h"

#include <QElapsedTimer>
#include <QImage>
#include <QRegularExpression>
#include <algorithm>

#include "AppLogger.h"
#include "IOcrEngine.h"
#include "ITemplateMatcher.h"

namespace {

    QImage preprocessBlockForOcr(const QImage& src, bool invert) {
        if (src.isNull()) return src;

        QImage gray = src.convertToFormat(QImage::Format_Grayscale8);
        const int w = gray.width();
        const int h = gray.height();

        int hist[256] = { 0 };
        for (int y = 0; y < h; ++y) {
            const uchar* line = gray.constScanLine(y);
            for (int x = 0; x < w; ++x) hist[line[x]]++;
        }

        const int totalPixels = w * h;
        int lowCut = 0, highCut = 255, acc = 0;
        for (int i = 0; i < 256; ++i) {
            acc += hist[i];
            if (acc >= totalPixels * 0.02) { lowCut = i; break; }
        }
        acc = 0;
        for (int i = 255; i >= 0; --i) {
            acc += hist[i];
            if (acc >= totalPixels * 0.02) { highCut = i; break; }
        }

        const int range = std::max(1, highCut - lowCut);
        QImage out(w, h, QImage::Format_Grayscale8);
        for (int y = 0; y < h; ++y) {
            const uchar* s = gray.constScanLine(y);
            uchar* d = out.scanLine(y);
            for (int x = 0; x < w; ++x) {
                int val = ((s[x] - lowCut) * 255) / range;
                val = std::clamp(val, 0, 255);
                d[x] = static_cast<uchar>(invert ? (255 - val) : val);
            }
        }
        return out;
    }

    void parseUpperBlockText(const QString& fullText, QVector<RoiResult>& outRois) {
        const QStringList lines = fullText.split(QRegularExpression(QStringLiteral("[\r\n]+")), Qt::SkipEmptyParts);

        QString foundProduct;
        QString foundFcc;

        const QRegularExpression reProduct(QStringLiteral("\\b([A-Z0-9]{2,5}-[A-Z0-9]{2,6})\\b"));
        const QRegularExpression reFcc(QStringLiteral("FCC\\s*ID\\s*[:\\-]?\\s*([A-Z0-9]{5,12})"));

        for (const QString& rawLine : lines) {
            const QString line = rawLine.trimmed().toUpper();
            if (foundProduct.isEmpty()) {
                auto m = reProduct.match(line);
                if (m.hasMatch()) foundProduct = m.captured(1);
            }
            if (foundFcc.isEmpty()) {
                auto m = reFcc.match(line);
                if (m.hasMatch()) foundFcc = m.captured(1);
            }
        }

        auto makeFieldResult = [](const QString& fieldName, const QString& val) {
            RoiResult r;
            r.name = fieldName;
            r.type = QStringLiteral("text");
            r.text = val;
            r.rawText = val;
            r.pass = !val.isEmpty();
            return r;
            };

        outRois.push_back(makeFieldResult(QStringLiteral("productName"), foundProduct));
        outRois.push_back(makeFieldResult(QStringLiteral("fccId"), foundFcc));
    }

    class QtInspectionEngine final : public IInspectionEngine {
    public:
        QString name() const override { return QStringLiteral("QtInspectionEngine"); }

        InspectionResult inspect(const QImage& frame,
            const QVector<RoiDef>& rois) override {
            QElapsedTimer t; t.start();
            InspectionResult r;
            if (frame.isNull()) {
                r.error = QStringLiteral("empty frame");
                return r;
            }
            static std::unique_ptr<IOcrEngine> ocr = createOcrEngine();
            static std::unique_ptr<ITemplateMatcher> tmpl = createTemplateMatcher();

            bool overall = true;
            for (const auto& def : rois) {
                if (!def.enabled) continue;
                const QImage cropped = frame.copy(def.roi);

                if (def.type == QStringLiteral("logo")) {
                    RoiResult rr = tmpl ? tmpl->match(def.name, cropped, def) : RoiResult{};
                    if (!tmpl) rr.error = QStringLiteral("template matcher unavailable");
                    if (!rr.pass || !rr.error.isEmpty()) overall = false;
                    r.rois.push_back(rr);
                }
                else if (def.name == QStringLiteral("textBlock")) {
                    if (!ocr) {
                        RoiResult errR;
                        errR.name = def.name;
                        errR.type = QStringLiteral("text");
                        errR.error = QStringLiteral("OCR engine unavailable");
                        r.rois.push_back(errR);
                        overall = false;
                        continue;
                    }

                    const QImage ocrReady = preprocessBlockForOcr(cropped, true);
                    ocrReady.save(QStringLiteral("debug_textBlock.png"));

                    RoiResult blockRes = ocr->recognize(def.name, ocrReady, def, 70.0);
                    AppLogger::instance().info(QStringLiteral("[OCR RAW TEXT BLOCK]:\n%1").arg(blockRes.rawText));

                    const int beforeCount = r.rois.size();
                    parseUpperBlockText(blockRes.rawText, r.rois);

                    for (int i = beforeCount; i < r.rois.size(); ++i) {
                        if (!r.rois[i].pass) overall = false;
                    }
                }
                else {
                    const bool shouldInvert = def.invert;
                    const QImage ocrReady = preprocessBlockForOcr(cropped, shouldInvert);
                    ocrReady.save(QStringLiteral("debug_%1.png").arg(def.name));

                    RoiResult rr = ocr ? ocr->recognize(def.name, ocrReady, def, 70.0) : RoiResult{};
                    if (!ocr) {
                        // Keep the field identity so the diagnostics table does not
                        // show an anonymous " (): OCR engine unavailable" row.
                        rr.name = def.name;
                        rr.type = QStringLiteral("text");
                        rr.error = QStringLiteral("OCR engine unavailable");
                    }
                    if (!rr.pass || !rr.error.isEmpty()) overall = false;
                    r.rois.push_back(rr);
                }
            }
            r.valid = true;
            r.elapsedMs = t.elapsed();
            r.overallPass = overall;
            return r;
        }
    };

}

std::unique_ptr<IInspectionEngine> createInspectionEngine() {
    AppLogger::instance().info(QStringLiteral("[Inspection] using QtInspectionEngine (Tesseract + Qt template matcher)"));
    return std::make_unique<QtInspectionEngine>();
}
