#include <QApplication>
#include <QDir>

#include "AuthService.h"
#include "LanguageManager.h"
#include "LoginDialog.h"
#include "MainWindow.h"
#include "aoi/CameraConfig.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFont>
#include <QIcon>
#include <QTextStream>

static void loadAppStylesheet() {
    const QStringList candidates = {
        QApplication::applicationDirPath() + "/theme.qss",
        QApplication::applicationDirPath() + "/../theme.qss",
        QDir::currentPath() + "/app/theme.qss",
    };
    for (const QString& path : candidates) {
        if (!QFileInfo::exists(path)) continue;
        QFile file(path);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qApp->setStyleSheet(QString::fromUtf8(file.readAll()));
            file.close();
            qInfo("Loaded stylesheet: %s", qUtf8Printable(path));
            return;
        }
    }
    qWarning("theme.qss not found in any candidate location");
}

static void loadAppIcon() {
    const QStringList candidates = {
        QApplication::applicationDirPath() + "/icons/parrot_aoi.ico",
        QApplication::applicationDirPath() + "/icons/parrot_aoi.png",
        QApplication::applicationDirPath() + "/../assets/icons/parrot_aoi.ico",
        QApplication::applicationDirPath() + "/../assets/icons/parrot_aoi.png",
        QDir::currentPath() + "/app/icons/parrot_aoi.ico",
    };
    for (const QString& path : candidates) {
        if (!QFileInfo::exists(path)) continue;
        QIcon icon(path);
        if (!icon.isNull()) {
            qApp->setWindowIcon(icon);
            qInfo("Loaded app icon: %s", qUtf8Printable(path));
            return;
        }
    }
    qWarning("App icon not found in any candidate location");
}

static void loadFonts() {
    const QStringList fontFiles = {
        QCoreApplication::applicationDirPath() + "/fonts/RobotoSlab-VariableFont_wght.ttf",
    };
    for (const QString& f : fontFiles) {
        if (!QFileInfo::exists(f)) {
            qWarning("Font not found: %s", qUtf8Printable(f));
            continue;
        }
        int id = QFontDatabase::addApplicationFont(f);
        if (id != -1) {
            qInfo("Loaded font: %s",
                  qUtf8Printable(QFontDatabase::applicationFontFamilies(id).value(0)));
        }
    }
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);

    loadAppIcon();

    LanguageManager::instance().setLanguage(Language::English);
    loadFonts();

    AuthService::instance().loadUsers();

    loadAppStylesheet();

    LoginDialog login;
    if (login.exec() != QDialog::Accepted) {
        return 0;
    }

    aoi::CameraConfig cfg;
    cfg.source = "file";
    if (argc > 1) {
        cfg.filePattern = argv[1];
    } else {
        QDir baseDir(QApplication::applicationDirPath());
        const QStringList candidates = {
            "data/samples",
            baseDir.filePath("data/samples"),
            baseDir.filePath("../data/samples"),
            baseDir.filePath("../../data/samples"),
            baseDir.filePath("../../../data/samples"),
            baseDir.filePath("../../../../data/samples"),
        };
        cfg.filePattern = "data/samples";
        for (const QString& p : candidates) {
            if (QDir(p).exists()) { cfg.filePattern = p.toStdString(); break; }
        }
    }

    MainWindow window(cfg);
    window.resize(1440, 900);
    window.show();

    return app.exec();
}
