#include <QApplication>
#include <QIcon>

#include "AuthService.h"
#include "LanguageManager.h"
#include "LoginDialog.h"
#include "MainWindow.h"
#include "SessionManager.h"
#include "aoi/CameraConfig.h"
#include "ui/widgets/Toast.h"
#include "services/CameraSettingsStore.h"
#include "services/ThemeLoader.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFont>
#include <QTextStream>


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

    aoi::ThemeLoader::applyTo(qApp);

    AuthService::instance().loadUsers();


    aoi::CameraConfig cfg;
    cfg.source = "file";

    // Settings -> Apply is persisted next to the executable (camera_settings.json).
    // It overrides the defaults above; a missing file just keeps the defaults.
    {
        QString err;
        const QString settingsPath = aoi::cameraSettingsPath();
        if (aoi::loadCameraSettings(settingsPath, cfg, &err)) {
            qInfo("[Config] camera settings loaded from %s (source=%s ip=%s cropMode=%d cropPct=%d)",
                  qUtf8Printable(settingsPath), cfg.source.c_str(), cfg.ip.c_str(),
                  cfg.cropMode, cfg.cropPct);
        } else if (!err.isEmpty()) {
            qWarning("[Config] camera settings ignored (%s): %s",
                     qUtf8Printable(settingsPath), qUtf8Printable(err));
        }
    }

    if (argc > 1) {
        // An explicit image/folder argument always forces the file source.
        cfg.source = "file";
        cfg.filePattern = argv[1];
    } else if (cfg.source == "file") {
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