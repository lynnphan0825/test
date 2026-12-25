#include "IOcrEngine.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>
#include <QCoreApplication>

#include "AppLogger.h"
#include "OcrParsing.h"

namespace {

// Locate tesseract.exe without hardcoding any machine/user path.
// Order: explicit override -> copy bundled beside the app -> per-machine
// installs (Program Files, per-user %LOCALAPPDATA%) -> installer registry key
// -> PATH. Result is cached: the executable does not move while we run.
QString findTesseractExe() {
    static const QString found = []() -> QString {
        QStringList candidates;

        auto addExeOrDir = [&candidates](const QString& value) {
            if (value.isEmpty()) return;
            const QFileInfo fi(value);
            if (fi.isDir()) candidates << QDir::cleanPath(fi.absoluteFilePath()) + QStringLiteral("/tesseract.exe");
            else candidates << value;
        };

        // 1. Explicit override: TESSERACT_EXE may point at the exe or its folder.
        addExeOrDir(qEnvironmentVariable("TESSERACT_EXE"));
        addExeOrDir(qEnvironmentVariable("TESSERACT_ROOT"));

        // 2. Bundled with the deploy package (preferred on an offline AOI PC).
        const QString appDir = QCoreApplication::applicationDirPath();
        candidates << appDir + QStringLiteral("/Tesseract-OCR/tesseract.exe")
                   << appDir + QStringLiteral("/tesseract/tesseract.exe")
                   << appDir + QStringLiteral("/../Tesseract-OCR/tesseract.exe");

        // 3. Per-machine installs, derived from the environment (never from a
        //    hardcoded user name).
        const QString localAppData = qEnvironmentVariable("LOCALAPPDATA");
        const QString appData      = qEnvironmentVariable("APPDATA");
        QStringList roots = {
            qEnvironmentVariable("ProgramW6432"),
            qEnvironmentVariable("ProgramFiles"),
            qEnvironmentVariable("ProgramFiles(x86)"),
        };
        if (!localAppData.isEmpty()) {
            roots << localAppData + QStringLiteral("/Programs")  // UB Mannheim per-user default
                  << localAppData;
        }
        if (!appData.isEmpty()) roots << appData;
        for (const auto& root : roots) {
            if (root.isEmpty()) continue;
            candidates << root + QStringLiteral("/Tesseract-OCR/tesseract.exe");
        }
        candidates << QStringLiteral("C:/Tools/Tesseract-OCR/tesseract.exe");

        // 4. Installer-recorded location.
        for (const auto hive : { "HKEY_LOCAL_MACHINE", "HKEY_CURRENT_USER" }) {
            QSettings reg(QString::fromLatin1(hive) + QStringLiteral("/SOFTWARE/Tesseract-OCR"),
                          QSettings::NativeFormat);
            const QString dir = reg.value(QStringLiteral("InstallDir")).toString();
            if (!dir.isEmpty()) candidates << QDir::cleanPath(dir) + QStringLiteral("/tesseract.exe");
        }

        // 5. Whatever is on PATH.
        const QString onPath = QStandardPaths::findExecutable(QStringLiteral("tesseract"));
        if (!onPath.isEmpty()) candidates << onPath;

        for (const auto& p : candidates) {
            if (p.isEmpty()) continue;
            if (QFileInfo::exists(p)) return QDir::cleanPath(p);
        }
        return QString();
    }();
    return found;
}

namespace {

QString readTextFile(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.readAll());
}

} // namespace

class TesseractCliEngine final : public IOcrEngine {
public:
    QString name() const override { return QStringLiteral("TesseractCliEngine"); }

    // One Tesseract process per line writes BOTH the hOCR (per-character
    // confidences with lstm_choice_mode=2) and the TSV (word boxes + word
    // confidence). The -c options MUST come before "hocr tsv"; placed after the
    // config files Tesseract silently drops them from the hOCR output.
    OcrLineResult recognizeLine(const QImage& lineImage,
                                const OcrLineOptions& opts) const override {
        OcrLineResult r;
        if (lineImage.isNull()) {
            r.error = QStringLiteral("empty line image");
            return r;
        }
        const QString exe = findTesseractExe();
        if (exe.isEmpty()) {
            r.error = QStringLiteral("tesseract.exe not found");
            return r;
        }

        QTemporaryDir dir(QDir::tempPath() + QStringLiteral("/aoi_ocr_line_XXXXXX"));
        if (!dir.isValid()) {
            r.error = QStringLiteral("cannot create temp dir");
            return r;
        }
        // BMP instead of PNG: the per-line image is tiny either way, and BMP
        // skips the (comparatively expensive) PNG encoder in every parallel call.
        const QString imgPath = dir.filePath(QStringLiteral("line.bmp"));
        if (!lineImage.save(imgPath, "BMP")) {
            r.error = QStringLiteral("cannot write temp image");
            return r;
        }
        const QString base = dir.filePath(QStringLiteral("line"));

        QStringList args;
        args << imgPath << base
             << "--psm" << QString::number(opts.psm)
             << "--oem" << QStringLiteral("1")
             << "-l" << QStringLiteral("eng")
             << "--dpi" << QStringLiteral("300");
        if (!opts.whitelist.isEmpty()) {
            args << "-c" << QStringLiteral("tessedit_char_whitelist=") + opts.whitelist;
        }
        args << "-c" << QStringLiteral("lstm_choice_mode=2")
             << "hocr" << "tsv";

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

        const QString tsv = readTextFile(base + QStringLiteral(".tsv"));
        const QString hocr = readTextFile(base + QStringLiteral(".hocr"));

        QVector<OcrToken> tokens = parseTsvWords(tsv);
        const QVector<HocrWord> words = parseHocrWords(hocr);
        attachCharConfs(tokens, words);

        OcrFilterOptions filter;
        filter.minConf = opts.minConf;
        filter.minAreaPx = opts.minAreaPx;
        const FilteredOcrLine line = filterOcrTokens(tokens, filter);
        r.text = line.text;
        r.charConfLog = line.charConfLog;
        r.dropped = line.droppedLog;
        r.minCharConf = line.minCharConf;
        r.meanCharConf = line.meanCharConf;
        return r;
    }
};

} // namespace

std::unique_ptr<IOcrEngine> createOcrEngine() {
    const QString exe = findTesseractExe();
    if (!exe.isEmpty()) {
        AppLogger::instance().info(
            QStringLiteral("[OCR] using TesseractCliEngine (found %1)").arg(exe));
        return std::make_unique<TesseractCliEngine>();
    }
    AppLogger::instance().info(
        QStringLiteral("[OCR] tesseract.exe not found (searched TESSERACT_EXE, app dir, "
                       "Program Files, %LOCALAPPDATA%, registry, PATH); OCR fields will "
                       "report the OCR engine unavailable"));
    return nullptr;
}
