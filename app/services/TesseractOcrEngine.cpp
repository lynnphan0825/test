#include "IOcrEngine.h"

#include <cstdio>
#include <vector>

#ifdef AOI_WITH_TESSERACT
#include <tesseract/baseapi.h>
#include <leptonica/allheaders.h>
#endif

#include "AppLogger.h"

namespace {

#ifdef AOI_WITH_TESSERACT

class TesseractOcrEngine final : public IOcrEngine {
public:
    TesseractOcrEngine() {
        api_ = tesseract::TessBaseAPICreate();
        if (!api_) {
            valid_ = false;
            return;
        }
        // OEM_DEFAULT + LSTM only is the modern default for tesseract 5
        if (tesseract::TessBaseAPIInit(api_, nullptr, "eng", tesseract::OEM_LSTM_ONLY) != 0) {
            AppLogger::instance().warn(QStringLiteral("[OCR] Tesseract init failed (no eng.traineddata?)"));
            tesseract::TessBaseAPIDelete(api_);
            api_ = nullptr;
            valid_ = false;
            return;
        }
        valid_ = true;
    }
    ~TesseractOcrEngine() override {
        if (api_) tesseract::TessBaseAPIDelete(api_);
    }

    QString name() const override { return QStringLiteral("TesseractOcrEngine"); }

    RoiResult recognize(const QString& name, const QImage& roi, const RoiDef& def,
                        double confidenceThreshold) override {
        RoiResult r;
        r.name = name;
        r.type = QStringLiteral("text");
        if (!valid_ || roi.isNull()) {
            r.error = QStringLiteral("engine unavailable or empty ROI");
            return r;
        }

        const QImage gray = roi.convertToFormat(QImage::Format_Grayscale8);
        const int w = gray.width();
        const int h = gray.height();
        const int bpl = gray.bytesPerLine();
        const uchar* bits = gray.bits();

        tesseract::TessBaseAPISetImage(api_, bits, w, h, 1, bpl);
        if (!def.whitelist.isEmpty()) {
            tesseract::TessBaseAPISetVariable(api_, "tessedit_char_whitelist", def.whitelist.toUtf8().constData());
        } else {
            tesseract::TessBaseAPISetVariable(api_, "tessedit_char_whitelist", "");
        }
        tesseract::TessBaseAPISetPageSegMode(api_, static_cast<tesseract::PageSegMode>(def.psm));

        std::string raw = tesseract::TessBaseAPIGetUTF8Text(api_);
        r.rawText = QString::fromUtf8(raw.c_str(), static_cast<int>(raw.size()));

        // Build per-char text with '*' for low-confidence words.
        // Tesseract returns word-level confidence via TessBaseAPIGetIterator().
        tesseract::TessResultIterator* it = tesseract::TessBaseAPIGetIterator(api_);
        QString marked;
        int lowConfCount = 0;
        double totalConf = 0.0;
        int wordCount = 0;
        if (it) {
            do {
                const char* word = tesseract::TessResultIteratorGetUTF8Text(it, tesseract::RIL_WORD);
                if (!word) continue;
                const float conf = tesseract::TessResultIteratorConfidence(it);
                totalConf += conf;
                wordCount++;
                const QString wstr = QString::fromUtf8(word);
                if (conf < confidenceThreshold) {
                    marked.append(wstr.length(), QLatin1Char('*'));
                    lowConfCount += wstr.length();
                } else {
                    marked.append(wstr);
                }
                tesseract::TessResultIteratorDelete(it, word);
            } while (tesseract::TessResultIteratorNext(it, tesseract::RIL_WORD));
            tesseract::TessResultIteratorDelete(it, nullptr);
        }
        r.text = marked.trimmed();
        r.meanConfidence = (wordCount > 0) ? (totalConf / wordCount) : 0.0;
        r.lowConfCount = lowConfCount;
        r.pass = (lowConfCount == 0);
        return r;
    }

private:
    tesseract::TessBaseAPI* api_ = nullptr;
    bool valid_ = false;
};

#else  // !AOI_WITH_TESSERACT

class TesseractOcrEngine final : public IOcrEngine {
public:
    QString name() const override { return QStringLiteral("TesseractOcrEngine(stub-not-built)"); }
    RoiResult recognize(const QString& name, const QImage&, const RoiDef&,
                        double) override {
        RoiResult r;
        r.name = name;
        r.type = QStringLiteral("text");
        r.error = QStringLiteral("Tesseract not compiled in this build");
        return r;
    }
};

#endif  // AOI_WITH_TESSERACT

}

std::unique_ptr<IOcrEngine> createOcrEngine() {
#ifdef AOI_WITH_TESSERACT
    AppLogger::instance().info(QStringLiteral("[OCR] using TesseractOcrEngine"));
    return std::make_unique<TesseractOcrEngine>();
#else
    AppLogger::instance().info(QStringLiteral("[OCR] using StubOcrEngine (Tesseract not enabled)"));
    return std::make_unique<TesseractOcrEngine>(); // stub variant when not built
#endif
}
