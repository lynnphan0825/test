#include <QApplication>

#include "MainWindow.h"
#include "LanguageManager.h"
#include "aoi/CameraConfig.h"

int main(int argc, char** argv) {
    QApplication app(argc, argv);

    LanguageManager::instance().setLanguage(Language::Vietnamese);

    aoi::CameraConfig cfg;
    cfg.source = "file";
    cfg.filePattern = (argc > 1) ? argv[1] : "data/samples";

    MainWindow window(cfg);
    window.resize(1440, 900);
    window.show();

    return app.exec();
}
