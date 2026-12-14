#include "IOcrEngine.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QUuid>
#include <QCoreApplication>

#include "AppLogger.h"

namespace {

class TesseractCliEngine final : public IOcrEngine {
public:
    QString name() const override { return QStringLiteral("TesseractCliEngine"); }

    RoiResult recognize(const QString& name, const QImage& roi, const RoiDef& def,
                        double) override {
        RoiResult r;
        r.name = name;
        r.type = QStringLiteral("text");
        if (roi.isNull()) {
            r.error = QStringLiteral("empty ROI");
            return r;
        }
        const QString exe = findTesseract();
        if (exe.isEmpty()) {
            r.error = QStringLiteral("tesseract.exe not found");
            return r;
        }

        QTemporaryFile tmp(QDir::tempPath() + QStringLiteral("/aoi_ocr_XXXXXX.png"));
        tmp.setAutoRemove(true);
        if (!tmp.open()) {
            r.error = QStringLiteral("cannot create temp file");
            return r;
        }
        const QString tmpPath = tmp.fileName();
        tmp.close();
        if (!roi.save(tmpPath, "PNG")) {
            r.error = QStringLiteral("cannot write temp image");
            return r;
        }

        QStringList args;
        args << tmpPath << "stdout";
        args << "--psm" << QString::number(def.psm);
        if (!def.whitelist.isEmpty()) {
            args << "-c" << QStringLiteral("tessedit_char_whitelist=") + def.whitelist;
        }

        QProcess proc;
        proc.start(exe, args);
        if (!proc.waitForStarted(5000)) {
            r.error = QStringLiteral("tesseract failed to start: %1").arg(proc.errorString());
            return r;
        }
        if (!proc.waitForFinished(10000)) {
            proc.kill();
            r.error = QStringLiteral("tesseract timeout");
            return r;
        }
        if (proc.exitCode() != 0) {
            r.error = QStringLiteral("tesseract exit=%1: %2")
                .arg(proc.exitCode()).arg(QString::fromUtf8(proc.readAllStandardError()));
            return r;
        }
        const QString rawText = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
        r.rawText = rawText;
        r.text = rawText;
        r.pass = !rawText.isEmpty();
        return r;
    }

private:
    static QString findTesseract() {
        const QString appDir = QCoreApplication::applicationDirPath();
        const QStringList candidates = {
            qEnvironmentVariable("TESSERACT_EXE"),
            // Bundled with deploy package (preferred for offline PC-prod)
            appDir + QStringLiteral("/Tesseract-OCR/tesseract.exe"),
            appDir + QStringLiteral("/tesseract/tesseract.exe"),
            appDir + QStringLiteral("/../Tesseract-OCR/tesseract.exe"),
            // System installs
            QStringLiteral("C:/Program Files/Tesseract-OCR/tesseract.exe"),
            QStringLiteral("C:/Program Files (x86)/Tesseract-OCR/tesseract.exe"),
            QStringLiteral("C:/Users/LYNN_PHAN/AppData/Local/Tesseract-OCR/tesseract.exe"),
            QStringLiteral("C:/Tools/Tesseract-OCR/tesseract.exe"),
        };
        for (const auto& p : candidates) {
            if (p.isEmpty()) continue;
            if (QFile::exists(p)) return p;
        }
        return QStandardPaths::findExecutable("tesseract.exe");
    }
};

}

std::unique_ptr<IOcrEngine> createOcrEngine() {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList probe = {
        qEnvironmentVariable("TESSERACT_EXE"),
        // Bundled with deploy package (preferred for offline PC-prod)
        appDir + QStringLiteral("/Tesseract-OCR/tesseract.exe"),
        appDir + QStringLiteral("/tesseract/tesseract.exe"),
        appDir + QStringLiteral("/../Tesseract-OCR/tesseract.exe"),
        // System installs
        QStringLiteral("C:/Program Files/Tesseract-OCR/tesseract.exe"),
        QStringLiteral("C:/Users/LYNN_PHAN/AppData/Local/Tesseract-OCR/tesseract.exe"),
        QStringLiteral("C:/Tools/Tesseract-OCR/tesseract.exe"),
    };
    for (const auto& p : probe) {
        if (!p.isEmpty() && QFile::exists(p)) {
            AppLogger::instance().info(QStringLiteral("[OCR] using TesseractCliEngine (found %1)").arg(p));
            return std::make_unique<TesseractCliEngine>();
        }
    }
    AppLogger::instance().info(QStringLiteral("[OCR] tesseract.exe not found; OCR will return placeholder fields"));
    return nullptr;
}
