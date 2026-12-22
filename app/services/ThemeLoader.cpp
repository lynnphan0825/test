#include "ThemeLoader.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

namespace aoi {

    namespace {

        QStringList candidateDirs() {
            const QString appDir = QApplication::applicationDirPath();
            return {
                appDir + QStringLiteral("/theme"),
                appDir + QStringLiteral("/../theme"),
                QStringLiteral("theme"),
            };
        }

    }  // namespace

    QString ThemeLoader::themeDir(QString* error) {
        for (const QString& d : candidateDirs()) {
            if (QDir(d).exists()) return d;
        }
        if (error) {
            *error = QStringLiteral(
                "theme directory not found (tried appDir/theme, ../theme, theme)");
        }
        return {};
    }

    QString ThemeLoader::merged(const QString& themeDir, QString* error) {
        QDir d(themeDir);
        if (!d.exists()) {
            if (error) *error = QStringLiteral("theme dir does not exist: %1").arg(themeDir);
            return {};
        }
        const QFileInfoList files = d.entryInfoList(
            QStringList{ QStringLiteral("*.qss") },
            QDir::Files | QDir::Readable,
            QDir::Name);  // sorted ascending by name
        if (files.isEmpty()) {
            if (error) *error = QStringLiteral("no *.qss files in %1").arg(themeDir);
            return {};
        }

        QString out;
        for (const QFileInfo& fi : files) {
            QFile f(fi.absoluteFilePath());
            if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
                if (error) *error = QStringLiteral("cannot read %1").arg(fi.absoluteFilePath());
                return {};
            }
            out += QString::fromUtf8(f.readAll());
            out += QLatin1Char('\n');  // separate files with a newline
        }
        return out;
    }

    QString ThemeLoader::merged(QString* error) {
        return merged(themeDir(error), error);
    }

    bool ThemeLoader::applyTo(QApplication* app) {
        QString err;
        const QString dir = themeDir(&err);
        if (dir.isEmpty()) {
            qWarning("[ThemeLoader] %s", qUtf8Printable(err));
            return false;
        }
        QString mergeErr;
        const QString qss = merged(dir, &mergeErr);
        if (qss.isEmpty()) {
            qWarning("[ThemeLoader] %s", qUtf8Printable(mergeErr));
            return false;
        }
        app->setStyleSheet(qss);
        return true;
    }

} // namespace aoi