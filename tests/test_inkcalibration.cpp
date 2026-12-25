#include "InkCalibrationLog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

static QString readAll(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    // File is opened in text mode on Windows -> CRLF line endings.
    return QString::fromUtf8(f.readAll()).replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
}

static void testHeaderAndRowFormatting() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("nested/logs/ink_calibration.csv"); // folder auto-created

    InkCalibrationRow ok;
    ok.timestamp = QStringLiteral("2026-12-25 09:19:57.246");
    ok.serial = QStringLiteral("BN2A00333");
    ok.verdict = QStringLiteral("PASS");
    ok.textBlockInkRatio = 0.1406;
    ok.serialInkRatio = 0.0734;
    ok.serialInkWidth = 648;
    QString err;
    CHECK(appendInkCalibrationRow(path, ok, &err));
    CHECK(err.isEmpty());

    const QStringList lines = readAll(path).split('\n', Qt::SkipEmptyParts);
    CHECK(lines.size() == 2);
    CHECK(lines[0] == QStringLiteral(
        "timestamp,serial,verdict,textBlock.inkRatio,serial.inkRatio,serial.inkWidth,errors"));
    CHECK(lines[1] == QStringLiteral(
        "2026-12-25 09:19:57.246,BN2A00333,PASS,0.1406,0.0734,648,"));
}

static void testEscapingAndBlanks() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("ink_calibration.csv");

    InkCalibrationRow row;
    row.timestamp = QStringLiteral("2026-12-25 09:23:03.825");
    row.serial = QStringLiteral("849452096");
    row.verdict = QStringLiteral("NG");
    row.textBlockInkRatio = -1.0;   // not measured -> empty cell
    row.serialInkRatio = 0.0;       // measured zero stays "0.0000"
    row.serialInkWidth = -1;        // not measured -> empty cell
    row.errors << QStringLiteral("textBlock: line 2: not detected, \"BN2-MBK1\"")
               << QStringLiteral("serialId: text rule: bad format");
    QString err;
    CHECK(appendInkCalibrationRow(path, row, &err));
    CHECK(err.isEmpty());

    // Second append must not repeat the header.
    InkCalibrationRow invalid;
    invalid.timestamp = QStringLiteral("2026-12-25 09:24:00.000");
    invalid.verdict = QStringLiteral("INVALID");
    invalid.errors << QStringLiteral("empty frame");
    CHECK(appendInkCalibrationRow(path, invalid, &err));

    const QString content = readAll(path);
    const QStringList lines = content.split('\n', Qt::SkipEmptyParts);
    CHECK(lines.size() == 3);
    CHECK(lines[1] == QStringLiteral(
        "2026-12-25 09:23:03.825,849452096,NG,,0.0000,,\"textBlock: line 2: not detected, \"\"BN2-MBK1\"\" | serialId: text rule: bad format\""));
    CHECK(lines[2] == QStringLiteral(
        "2026-12-25 09:24:00.000,,INVALID,,,,empty frame"));
    CHECK(content.count(QStringLiteral("timestamp,serial,verdict")) == 1);
}

static void testTimestampDefaultsToNow() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("ink_calibration.csv");
    InkCalibrationRow row;
    row.verdict = QStringLiteral("PASS");
    CHECK(appendInkCalibrationRow(path, row, nullptr));
    const QStringList lines = readAll(path).split('\n', Qt::SkipEmptyParts);
    CHECK(lines.size() == 2);
    const QString stamp = lines[1].section(',', 0, 0);
    // "yyyy-MM-dd HH:mm:ss.zzz" -> length 23 and starts with the current year
    CHECK(stamp.size() == 23);
    CHECK(stamp.startsWith(QStringLiteral("20")));
}

static void testPathIsUnderAppLogs() {
    const QString p = inkCalibrationCsvPath();
    CHECK(p.endsWith(QStringLiteral("logs/ink_calibration.csv")));
    CHECK(QFileInfo(p).absolutePath()
          == QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("logs")));
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    (void)app;
    testHeaderAndRowFormatting();
    testEscapingAndBlanks();
    testTimestampDefaultsToNow();
    testPathIsUnderAppLogs();
    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: InkCalibrationLog passed all checks\n");
    return 0;
}
