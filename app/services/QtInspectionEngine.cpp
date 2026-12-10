#include "IInspectionEngine.h"

#include <QElapsedTimer>

#include "AppLogger.h"
#include "IOcrEngine.h"
#include "ITemplateMatcher.h"

namespace {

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
            RoiResult rr;
            rr.name = def.name;
            rr.type = def.type;
            const QImage cropped = frame.copy(def.roi);
            if (def.type == QStringLiteral("logo")) {
                rr = tmpl ? tmpl->match(def.name, cropped, def) : RoiResult{};
                if (!tmpl) rr.error = QStringLiteral("template matcher unavailable");
            } else {
                if (ocr) {
                    rr = ocr->recognize(def.name, cropped, def, 70.0);
                } else {
                    rr.name = def.name;
                    rr.type = QStringLiteral("text");
                    rr.text = QStringLiteral("---");
                    rr.error = QStringLiteral("OCR engine unavailable (tesseract.exe not found)");
                }
            }
            if (!rr.pass && rr.error.isEmpty()) overall = false;
            if (!rr.error.isEmpty()) overall = false;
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
    return std::make_unique<QtInspectionEngine>();
}
