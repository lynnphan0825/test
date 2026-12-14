#include <QApplication>
#include <QDir>
#include <QIcon>

#include "AuthService.h"
#include "LanguageManager.h"
#include "LoginDialog.h"
#include "MainWindow.h"
#include "SessionManager.h"
#include "aoi/CameraConfig.h"
#include "ui/widgets/Toast.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFont>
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
        QCoreApplication::applicationDirPath() + "/fonts/Tektur-VariableFont_wdth,wght.ttf",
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

    // Loop: LoginDialog <-> MainWindow.
    // After logout, MainWindow closes (SessionManager.loggedOut signal) but app must
    // NOT exit. We re-show LoginDialog until the user closes it (Rejected) or
    // MainWindow is closed for any other reason (e.g. window X clicked while still
    // logged in).
    bool quit = false;
    while (!quit) {
        LoginDialog login;
        if (login.exec() != QDialog::Accepted) {
            quit = true;
            break;
        }

        MainWindow window(cfg);
        window.show();

        // Show welcome toast on the MainWindow (not on LoginDialog, which would
        // dispose the toast when accept() closes the dialog).
        const QString username = SessionManager::instance().username();
        if (!username.isEmpty()) {
            Toast::showMessage(&window,
                               LanguageManager::instance().text("authWelcome").arg(username),
                               Toast::Severity::Success,
                               2500);
        }

        app.exec();  // blocks until window closes

        // If user is still logged in, they closed the window via X (real quit).
        // If not logged in, they hit Logout -> re-show LoginDialog.
        if (AuthService::instance().isLoggedIn()) {
            quit = true;
        }
        // else: loop back to show LoginDialog again
    }

    return 0;
}