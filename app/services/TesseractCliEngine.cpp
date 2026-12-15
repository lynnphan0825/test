#include "IOcrEngine.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QUuid>
#include <QCoreApplication>

#include "AppLogger.h"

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
        const QString exe = findTesseractExe();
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
                       "Program Files, %LOCALAPPDATA%, registry, PATH); OCR will return "
                       "placeholder fields"));
    return nullptr;
}
