#include <QApplication>
#include <QDir>

#include "MainWindow.h"
#include "LanguageManager.h"
#include "aoi/CameraConfig.h"

int main(int argc, char** argv) {
    QApplication app(argc, argv);

    LanguageManager::instance().setLanguage(Language::Vietnamese);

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
