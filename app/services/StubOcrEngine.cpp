#include "IOcrEngine.h"

#include "AppLogger.h"

namespace {

class StubOcrEngine final : public IOcrEngine {
public:
    QString name() const override { return QStringLiteral("StubOcrEngine"); }

    RoiResult recognize(const QString& name, const QImage&, const RoiDef&,
                        double) override {
        RoiResult r;
        r.name = name;
        r.type = QStringLiteral("text");
        r.text = QStringLiteral("---");
        r.pass = true;
        return r;
    }
};

}

std::unique_ptr<IOcrEngine> createOcrEngine() {
    AppLogger::instance().info(QStringLiteral("[OCR] using StubOcrEngine (Tesseract not enabled at build time)"));
    return std::make_unique<StubOcrEngine>();
}
