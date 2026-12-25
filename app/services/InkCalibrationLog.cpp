#include "InkCalibrationLog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

namespace {

const QString kHeader = QStringLiteral(
    "timestamp,serial,verdict,textBlock.inkRatio,serial.inkRatio,serial.inkWidth,errors");

QString csvField(const QString& value) {
    const bool needsQuotes = value.contains(QLatin1Char(','))
        || value.contains(QLatin1Char('"'))
        || value.contains(QLatin1Char('\n'))
        || value.contains(QLatin1Char('\r'));
    if (!needsQuotes) return value;
    QString escaped = value;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QString ratioField(double value) {
    return value >= 0.0 ? QString::number(value, 'f', 4) : QString();
}

} // namespace

QString inkCalibrationCsvPath() {
    return QDir(QCoreApplication::applicationDirPath())
        .filePath(QStringLiteral("logs/ink_calibration.csv"));
}

bool appendInkCalibrationRow(const QString& path, const InkCalibrationRow& row,
                             QString* error) {
    const QFileInfo fi(path);
    if (!QDir().mkpath(fi.absolutePath())) {
        if (error) *error = QStringLiteral("cannot create folder %1").arg(fi.absolutePath());
        return false;
    }

    QFile f(path);
    const bool isNew = !f.exists() || f.size() == 0;
    if (!f.open(QIODevice::Append | QIODevice::Text)) {
        if (error) *error = QStringLiteral("cannot open %1: %2").arg(path, f.errorString());
        return false;
    }

    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    if (isNew) {
        out << kHeader << '\n';
    }

    const QString stamp = row.timestamp.isEmpty()
        ? QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"))
        : row.timestamp;

    const QStringList fields = {
        csvField(stamp),
        csvField(row.serial.trimmed()),
        csvField(row.verdict),
        ratioField(row.textBlockInkRatio),
        ratioField(row.serialInkRatio),
        row.serialInkWidth >= 0 ? QString::number(row.serialInkWidth) : QString(),
        csvField(row.errors.join(QStringLiteral(" | "))),
    };
    out << fields.join(QLatin1Char(',')) << '\n';
    out.flush();
    if (out.status() != QTextStream::Ok) {
        if (error) *error = QStringLiteral("write failed: %1").arg(path);
        return false;
    }
    return true;
}
