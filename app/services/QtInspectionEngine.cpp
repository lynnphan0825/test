#include "IInspectionEngine.h"

#include <QElapsedTimer>
#include <QImage>
#include <QRegularExpression>
#include <algorithm>

#include "AppLogger.h"
#include "IOcrEngine.h"
#include "ITemplateMatcher.h"
#include "InkRules.h"
#include "TextRules.h"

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
        const QRegularExpression reFcc(
        QStringLiteral("FCC\\s*(?:ID|1D|I\\s*D)\\s*[:\\-]?\\s*([A-Z0-9]{5,12})"));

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

    TextRuleConfig ruleConfigFor(const RoiDef& def) {
        TextRuleConfig cfg;
        cfg.expectedText = def.expectedText;
        cfg.format = def.format;
        cfg.ambiguousFix = def.ambiguousFix;
        cfg.ignoreTrailingPunct = def.ignoreTrailingPunct;
        return cfg;
    }

    // Text rules are recipe data, so a mismatch has to say exactly which line and
    // which character is off: that log is what the operator tunes ROI/psm with.
    void logTextRules(const QString& field, const TextRuleResult& res) {
        if (!res.configured) return;
        auto& log = AppLogger::instance();
        for (const QString& repair : res.repairs) {
            log.info(QStringLiteral("[Inspection] %1 text repair: %2").arg(field, repair));
        }
        if (res.pass) {
            log.info(QStringLiteral("[Inspection] %1 text rule %2").arg(field, res.summary()));
            return;
        }
        for (const QString& problem : res.problems) {
            log.warn(QStringLiteral("[Inspection] %1 text rule: %2").arg(field, problem));
        }
        log.warn(QStringLiteral("[Inspection] %1 text rule %2 - tune ROI / psm / invert using the lines above")
                     .arg(field, res.summary()));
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
                    // How much bright area the ROI carries: a logo that was not
                    // printed at all has nothing for the matcher to score.
                    const double inkRatio = brightRatio(cropped);
                    RoiResult rr;
                    if (!tmpl) {
                        rr.name = def.name;
                        rr.type = QStringLiteral("logo");
                        rr.error = QStringLiteral("template matcher unavailable");
                    }
                    else if (def.minInkRatio > 0.0 && inkRatio < def.minInkRatio) {
                        rr.name = def.name;
                        rr.type = QStringLiteral("logo");
                        rr.error = QStringLiteral("LOGO_NOT_PRINTED (inkRatio=%1 < %2)")
                                       .arg(inkRatio, 0, 'f', 4)
                                       .arg(def.minInkRatio, 0, 'f', 4);
                    }
                    else {
                        rr = tmpl->match(def.name, cropped, def);
                        // Shift check: the peak is where the print actually sits, so
                        // a logo that slid off its position is a placement defect.
                        if (def.maxShiftPx > 0 && rr.matchPeakValid
                            && (qAbs(rr.matchDx) > def.maxShiftPx
                                || qAbs(rr.matchDy) > def.maxShiftPx)) {
                            rr.pass = false;
                            const QString detail =
                                QStringLiteral("LOGO_OFFSET (dx=%1, dy=%2, max=%3)")
                                    .arg(rr.matchDx)
                                    .arg(rr.matchDy)
                                    .arg(def.maxShiftPx);
                            rr.error = rr.error.isEmpty()
                                           ? detail
                                           : rr.error + QStringLiteral("; ") + detail;
                        }
                    }
                    const QString verdict = !rr.error.isEmpty()
                                                ? QStringLiteral("FAIL: %1").arg(rr.error)
                                                : (rr.pass ? QStringLiteral("PASS")
                                                           : QStringLiteral("FAIL"));
                    AppLogger::instance().info(
                        QStringLiteral("[Inspection] %1 logo inkRatio=%2 score=%3 dx=%4 dy=%5 threshold=%6 -> %7")
                            .arg(def.name)
                            .arg(inkRatio, 0, 'f', 4)
                            .arg(rr.score, 0, 'f', 4)
                            .arg(rr.matchDx)
                            .arg(rr.matchDy)
                            .arg(def.matchThreshold, 0, 'f', 2)
                            .arg(verdict));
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

                    // Recipe driven text rules first: the repaired lines are what
                    // productName / fccId must be parsed from, otherwise a fixed
                    // OCR confusion would still show up raw in the info panel.
                    const TextRuleResult rules =
                        evaluateTextRules(blockRes.rawText, ruleConfigFor(def));
                    const QString parseSource =
                        (rules.configured && !rules.lines.isEmpty())
                            ? rules.lines.join(QStringLiteral("\n"))
                            : blockRes.rawText;
                    parseUpperBlockText(parseSource, r.rois);

                    for (int i = beforeCount; i < r.rois.size(); ++i) {
                        if (!r.rois[i].pass) overall = false;
                    }

                    logTextRules(def.name, rules);
                    if (rules.configured) {
                        RoiResult ruleRow;
                        ruleRow.name = def.name;
                        ruleRow.type = QStringLiteral("text");
                        // Repaired value, so the diagnostics row agrees with
                        // productName/fccId instead of showing the raw confusion.
                        ruleRow.text = rules.lines.isEmpty()
                                           ? rules.normalized
                                           : rules.lines.join(QLatin1Char('|'));
                        ruleRow.rawText = blockRes.rawText;
                        ruleRow.pass = rules.pass;
                        if (!rules.pass) {
                            ruleRow.error = QStringLiteral("text rule: %1")
                                                .arg(rules.problems.join(QStringLiteral(" | ")));
                        }
                        r.rois.push_back(ruleRow);
                        if (!rules.pass) overall = false;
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

                    const TextRuleResult rules =
                        evaluateTextRules(rr.rawText, ruleConfigFor(def));
                    logTextRules(def.name, rules);
                    if (rules.configured && !rules.pass) {
                        rr.pass = false;
                        const QString detail = QStringLiteral("text rule: %1")
                                                   .arg(rules.problems.join(QStringLiteral(" | ")));
                        rr.error = rr.error.isEmpty() ? detail
                                                     : rr.error + QStringLiteral("; ") + detail;
                    }
                    // Print geometry on the original (non-inverted) crop: how far
                    // the ink sits from the white patch edge and how much ink there
                    // is at all.
                    if (def.minMarginPx > 0 || def.minInkRatio > 0.0 || def.refInkRatio > 0.0
                        || def.refInkWidth > 0) {
                        const SerialGeometry geo = analyzeSerialGeometry(
                            cropped, def.minMarginPx, def.minInkRatio, def.refInkRatio,
                            def.refInkWidth);
                        const QString patchStr = QStringLiteral("(%1,%2 %3x%4)")
                                                     .arg(geo.patchRect.x())
                                                     .arg(geo.patchRect.y())
                                                     .arg(geo.patchRect.width())
                                                     .arg(geo.patchRect.height());
                        const QString inkStr = QStringLiteral("(%1,%2 %3x%4)")
                                                   .arg(geo.inkRect.x())
                                                   .arg(geo.inkRect.y())
                                                   .arg(geo.inkRect.width())
                                                   .arg(geo.inkRect.height());
                        const QString marginStr = QStringLiteral("L=%1 R=%2 T=%3 B=%4 min=%5")
                                                      .arg(geo.marginL)
                                                      .arg(geo.marginR)
                                                      .arg(geo.marginT)
                                                      .arg(geo.marginB)
                                                      .arg(geo.minMargin);
                        AppLogger::instance().info(
                            QStringLiteral("[Inspection] %1 serial geometry patch=%2 ink=%3 margins %4 inkRatio=%5 patchFound=%6 ref=(%7, %8px)")
                                .arg(def.name, patchStr, inkStr, marginStr)
                                .arg(geo.inkRatio, 0, 'f', 4)
                                .arg(geo.patchFound ? QStringLiteral("yes") : QStringLiteral("no"))
                                .arg(def.refInkRatio, 0, 'f', 4)
                                .arg(def.refInkWidth));
                        if (!geo.problems.isEmpty()) {
                            rr.pass = false;
                            const QString detail = QStringLiteral("serial geometry: %1")
                                                       .arg(geo.problems.join(QStringLiteral(" | ")));
                            rr.error = rr.error.isEmpty()
                                           ? detail
                                           : rr.error + QStringLiteral("; ") + detail;
                        }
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
