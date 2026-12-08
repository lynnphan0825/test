#include <QApplication>
#include <QDir>

#include "AuthService.h"
#include "LanguageManager.h"
#include "LoginDialog.h"
#include "MainWindow.h"
#include "aoi/CameraConfig.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFont>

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

    LanguageManager::instance().setLanguage(Language::English);
    loadFonts();

    AuthService::instance().loadUsers();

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