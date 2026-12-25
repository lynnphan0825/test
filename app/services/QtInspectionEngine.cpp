#include "IInspectionEngine.h"

#include <QElapsedTimer>
#include <QImage>
#include <QRegularExpression>
#include <QtConcurrent/QtConcurrent>
#include <algorithm>

#include "AppLogger.h"
#include "IOcrEngine.h"
#include "ITemplateMatcher.h"
#include "InkRules.h"
#include "OcrPreprocess.h"
#include "TextRules.h"

namespace {

    // Debug PNGs (debug_*.png in the working directory) are written only when
    // AOI_OCR_DEBUG is set: production runs must not write 6 images per board.
    bool ocrDebugImagesEnabled() {
        static const bool enabled = qEnvironmentVariableIsSet("AOI_OCR_DEBUG");
        return enabled;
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

            // ---- Pass 1: prepare one OCR job per text line (and one per
            // single-line field). Logos are handled in pass 2 so all log lines
            // and result rows keep the recipe order.
            struct OcrJob {
                QImage image;
                OcrLineOptions opts;
                QString field;
                int lineNo = 0; // 1-based line inside a multi-line block, 0 = whole field
            };
            struct TextPlan {
                enum class Kind { Logo, MultiLine, SingleLine } kind = Kind::Logo;
                RoiDef def;
                bool ocrUnavailable = false;
                // Multi-line text block
                TextBlockInk ink;
                QVector<int> jobIds;
                // Single-line text field
                QImage cropped; // original crop, kept for the serial geometry check
                int jobId = -1;
            };
            QVector<OcrJob> jobs;
            QVector<TextPlan> plans;
            plans.reserve(rois.size());
            const IOcrEngine* ocrPtr = ocr.get();

            for (const auto& def : rois) {
                if (!def.enabled) continue;
                TextPlan p;
                p.def = def;

                if (def.type == QStringLiteral("logo")) {
                    p.kind = TextPlan::Kind::Logo;
                    plans.push_back(p);
                    continue;
                }

                if (def.expectedText.size() > 1) {
                    // Multi-line text block: denoise -> split lines -> one OCR
                    // job per line. Every line is its own Tesseract process.
                    p.kind = TextPlan::Kind::MultiLine;
                    if (!ocr) {
                        p.ocrUnavailable = true;
                        plans.push_back(p);
                        continue;
                    }
                    const QImage cropped = frame.copy(def.roi);
                    const QImage gray = toGray8(cropped);
                    const QImage base = normalizePolarity(gray, def.invert);
                    const QImage den = medianBlur(base, 3);

                    QVector<TextLineBand> bands = detectLineBands(den);
                    if (bands.isEmpty()) bands.push_back({ 0, den.height() });

                    // Ink gate first: a faint print (NG_02) is still legible for
                    // the improved OCR, so the density check decides faintness.
                    // OCR still runs on a failed ink gate to fill productName /
                    // fccId for the panel and the MES payload.
                    p.ink = analyzeTextBlockInk(
                        den, bands, def.minInkRatio, def.refInkRatio, def.faintInkFactor);
                    AppLogger::instance().info(
                        QStringLiteral("[Inspection] %1 ink inkRatio=%2 ref=%3 faintFactor=%4 minInkRatio=%5 bands=%6 -> %7")
                            .arg(def.name)
                            .arg(p.ink.inkRatio, 0, 'f', 4)
                            .arg(def.refInkRatio, 0, 'f', 4)
                            .arg(def.faintInkFactor, 0, 'f', 2)
                            .arg(def.minInkRatio, 0, 'f', 4)
                            .arg(p.ink.bandCount)
                            .arg(p.ink.problems.isEmpty() ? QStringLiteral("ok")
                                                          : p.ink.problems.join(QStringLiteral(" | "))));
                    for (const QString& problem : p.ink.problems) {
                        AppLogger::instance().warn(
                            QStringLiteral("[Inspection] %1 ink: %2").arg(def.name, problem));
                    }
                    if (ocrDebugImagesEnabled()) {
                        den.save(QStringLiteral("debug_%1.png").arg(def.name));
                    }

                    const int bandCount = bands.size();
                    const int expectedCount = def.expectedText.size();
                    for (int i = 0; i < bandCount; ++i) {
                        const TextLineBand& b = bands.at(i);
                        const int y0 = std::max(0, b.y0 - 2);
                        const int y1 = std::max(y0 + 1, std::min(den.height(), b.y1 + 2));
                        const QImage lineImg =
                            fitLineImage(den.copy(0, y0, den.width(), y1 - y0), 38, 20);
                        if (ocrDebugImagesEnabled()) {
                            lineImg.save(QStringLiteral("debug_%1_line%2.png")
                                             .arg(def.name).arg(i + 1));
                        }
                        int idx = i;
                        const int slot = expectedSlotForBand((b.y0 + b.y1) / 2, den.height(),
                                                             expectedCount, bandCount);
                        if (slot >= 0) idx = slot;
                        const QString expected = (idx >= 0 && idx < expectedCount)
                                                     ? def.expectedText.at(idx) : QString();
                        OcrJob job;
                        job.image = lineImg;
                        job.opts.psm = 7;
                        // Category whitelist of the expected wording (classes,
                        // not its exact letters): a misprint must stay readable
                        // as a wrong character instead of being forced right.
                        job.opts.whitelist = expected.isEmpty()
                                                 ? def.whitelist
                                                 : whitelistForLine(expected, def.whitelist);
                        job.field = def.name;
                        job.lineNo = i + 1;
                        p.jobIds.push_back(jobs.size());
                        jobs.push_back(job);
                    }
                    plans.push_back(p);
                }
                else {
                    // Single-line text field (serial id): native size, median 5x5
                    // denoise, median padding. Rescaling a serial id was measured
                    // to hurt recognition, so no cap-height resize here.
                    p.kind = TextPlan::Kind::SingleLine;
                    p.cropped = frame.copy(def.roi);
                    if (!ocr) {
                        p.ocrUnavailable = true;
                        plans.push_back(p);
                        continue;
                    }
                    const QImage gray = toGray8(p.cropped);
                    const QImage base = normalizePolarity(gray, def.invert);
                    const QImage ocrReady = padWithMedian(medianBlur(base, 5), 20);
                    if (ocrDebugImagesEnabled()) {
                        ocrReady.save(QStringLiteral("debug_%1.png").arg(def.name));
                    }
                    OcrJob job;
                    job.image = ocrReady;
                    job.opts.psm = def.psm;
                    job.opts.whitelist = def.whitelist;
                    job.field = def.name;
                    job.lineNo = 0;
                    p.jobId = jobs.size();
                    jobs.push_back(job);
                    plans.push_back(p);
                }
            }

            // ---- One parallel batch for ALL OCR jobs of the board (every line
            // of the text block plus the serial id): one process wave instead of
            // two sequential ones. blockingMapped keeps job order, so
            // jobResults[i] belongs to jobs[i].
            QVector<OcrLineResult> jobResults;
            jobResults.resize(jobs.size());
            if (ocrPtr && !jobs.isEmpty()) {
                QVector<int> jobIdx(jobs.size());
                for (int i = 0; i < jobs.size(); ++i) jobIdx[i] = i;
                jobResults = QtConcurrent::blockingMapped(
                    jobIdx, [&jobs, ocrPtr](int i) {
                        return ocrPtr->recognizeLine(jobs.at(i).image, jobs.at(i).opts);
                    });
            }

            // ---- Pass 2: evaluate every field in recipe order.
            for (const TextPlan& p : plans) {
                const RoiDef& def = p.def;

                if (p.kind == TextPlan::Kind::Logo) {
                    const QImage cropped = frame.copy(def.roi);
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
                    continue;
                }

                if (p.kind == TextPlan::Kind::MultiLine) {
                    if (p.ocrUnavailable) {
                        RoiResult errR;
                        errR.name = def.name;
                        errR.type = QStringLiteral("text");
                        errR.error = QStringLiteral("OCR engine unavailable");
                        r.rois.push_back(errR);
                        overall = false;
                        continue;
                    }

                    const int bandCount = p.jobIds.size();
                    QStringList lineTexts;
                    lineTexts.reserve(bandCount);
                    for (int i = 0; i < bandCount; ++i) {
                        const OcrLineResult& lr = jobResults.at(p.jobIds.at(i));
                        if (!lr.error.isEmpty()) {
                            AppLogger::instance().warn(
                                QStringLiteral("[OCR] %1 line %2 error: %3")
                                    .arg(def.name).arg(i + 1).arg(lr.error));
                        }
                        AppLogger::instance().info(
                            QStringLiteral("[OCR] %1 line %2 psm=%3 text=\"%4\" chars=[%5] minConf=%6 meanConf=%7 dropped=[%8]")
                                .arg(def.name)
                                .arg(i + 1)
                                .arg(jobs.at(p.jobIds.at(i)).opts.psm)
                                .arg(lr.text, lr.charConfLog.join(QLatin1Char(' ')))
                                .arg(lr.minCharConf, 0, 'f', 0)
                                .arg(lr.meanCharConf, 0, 'f', 0)
                                .arg(lr.dropped.join(QLatin1Char(' '))));
                        lineTexts << lr.text;
                    }
                    const QString rawText = lineTexts.join(QLatin1Char('\n'));
                    AppLogger::instance().info(QStringLiteral("[OCR RAW TEXT BLOCK]:\n%1").arg(rawText));

                    const int beforeCount = r.rois.size();

                    // Recipe driven text rules first: the repaired lines are what
                    // productName / fccId must be parsed from, otherwise a fixed
                    // OCR confusion would still show up raw in the info panel.
                    const TextRuleResult rules =
                        evaluateTextRules(rawText, ruleConfigFor(def));
                    const QString parseSource =
                        (rules.configured && !rules.lines.isEmpty())
                            ? rules.lines.join(QStringLiteral("\n"))
                            : rawText;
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
                        ruleRow.rawText = rawText;
                        ruleRow.inkRatio = p.ink.inkRatio;
                        QStringList problems;
                        if (!rules.pass) problems << rules.problems;
                        problems << p.ink.problems;
                        ruleRow.pass = problems.isEmpty();
                        if (!ruleRow.pass) {
                            ruleRow.error = QStringLiteral("text rule: %1")
                                                .arg(problems.join(QStringLiteral(" | ")));
                        }
                        r.rois.push_back(ruleRow);
                        if (!ruleRow.pass) overall = false;
                    }
                    else if (!p.ink.problems.isEmpty()) {
                        RoiResult ruleRow;
                        ruleRow.name = def.name;
                        ruleRow.type = QStringLiteral("text");
                        ruleRow.text = rawText;
                        ruleRow.rawText = rawText;
                        ruleRow.inkRatio = p.ink.inkRatio;
                        ruleRow.pass = false;
                        ruleRow.error = QStringLiteral("text ink: %1")
                                            .arg(p.ink.problems.join(QStringLiteral(" | ")));
                        r.rois.push_back(ruleRow);
                        overall = false;
                    }
                    continue;
                }

                // Single-line text field (serial id).
                RoiResult rr;
                rr.name = def.name;
                rr.type = QStringLiteral("text");
                if (!p.ocrUnavailable) {
                    const OcrLineResult& out = jobResults.at(p.jobId);
                    rr.text = out.text;
                    rr.rawText = out.text;
                    rr.pass = !out.text.isEmpty();
                    rr.meanConfidence = out.meanCharConf;
                    rr.error = out.error;
                    AppLogger::instance().info(
                        QStringLiteral("[OCR] %1 psm=%2 text=\"%3\" chars=[%4] minConf=%5 meanConf=%6 dropped=[%7]")
                            .arg(def.name)
                            .arg(def.psm)
                            .arg(out.text, out.charConfLog.join(QLatin1Char(' ')))
                            .arg(out.minCharConf, 0, 'f', 0)
                            .arg(out.meanCharConf, 0, 'f', 0)
                            .arg(out.dropped.join(QLatin1Char(' '))));
                    if (!out.error.isEmpty()) {
                        AppLogger::instance().warn(
                            QStringLiteral("[OCR] %1 error: %2").arg(def.name, out.error));
                    }
                }
                else {
                    // Keep the field identity so the diagnostics table does not
                    // show an anonymous " (): OCR engine unavailable" row.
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
                        p.cropped, def.minMarginPx, def.minInkRatio, def.refInkRatio,
                        def.refInkWidth);
                    rr.inkRatio = geo.inkRatio;
                    rr.inkWidth = geo.inkRect.width();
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

            r.valid = true;
            r.elapsedMs = t.elapsed();
            r.overallPass = overall;
            return r;
        }
    };

}

std::unique_ptr<IInspectionEngine> createInspectionEngine() {
    AppLogger::instance().info(QStringLiteral("[Inspection] using QtInspectionEngine (Tesseract + Qt template matcher)"));
    AppLogger::instance().info(
        QStringLiteral("[Inspection] OCR debug images: %1 (set AOI_OCR_DEBUG=1 to dump debug_*.png)")
            .arg(ocrDebugImagesEnabled() ? QStringLiteral("on") : QStringLiteral("off")));
    return std::make_unique<QtInspectionEngine>();
}
