#include "CameraSettingsStore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

static void testMissingFileKeepsDefaults() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("camera_settings.json");

    aoi::CameraConfig cfg;
    cfg.source = "file";
    cfg.ip = "10.0.0.1";
    QString err = "sentinel";
    CHECK(!aoi::loadCameraSettings(path, cfg, &err));
    CHECK(err.isEmpty());
    CHECK(cfg.source == "file");
    CHECK(cfg.ip == "10.0.0.1");
}

static void testRoundTrip() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("camera_settings.json");

    aoi::CameraConfig saved;
    saved.source = "gigE";
    saved.ip = "192.168.1.100";
    saved.filePattern = "data/samples"; // must NOT be persisted
    saved.exposureUs = 150000;
    saved.gainDb = 4.5;
    saved.blackLevel = 2;
    saved.autoWhiteBalanceOnce = false;
    saved.frameRateFps = 7.5;
    saved.frameRateEnabled = true;
    saved.gigePacketSize = 8164;
    saved.grabImageNodeNum = 6;
    saved.width = 3280;
    saved.height = 2188;
    saved.cropMode = 1;
    saved.cropPct = 60;

    QString err;
    CHECK(aoi::saveCameraSettings(path, saved, &err));
    CHECK(err.isEmpty());

    aoi::CameraConfig loaded; // built-in defaults
    CHECK(aoi::loadCameraSettings(path, loaded, &err));
    CHECK(err.isEmpty());
    CHECK(loaded.source == "gigE");
    CHECK(loaded.ip == "192.168.1.100");
    CHECK(loaded.filePattern.empty()); // launch argument owns filePattern
    CHECK(loaded.exposureUs == 150000);
    CHECK(loaded.gainDb > 4.49 && loaded.gainDb < 4.51);
    CHECK(loaded.blackLevel == 2);
    CHECK(loaded.autoWhiteBalanceOnce == false);
    CHECK(loaded.frameRateFps > 7.49 && loaded.frameRateFps < 7.51);
    CHECK(loaded.frameRateEnabled == true);
    CHECK(loaded.gigePacketSize == 8164);
    CHECK(loaded.grabImageNodeNum == 6);
    CHECK(loaded.width == 3280);
    CHECK(loaded.height == 2188);
    CHECK(loaded.cropMode == 1);
    CHECK(loaded.cropPct == 60);
}

static void testCorruptFileLeavesConfigUntouched() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("camera_settings.json");
    QFile f(path);
    CHECK(f.open(QIODevice::WriteOnly));
    f.write("{ this is not json");
    f.close();

    aoi::CameraConfig cfg;
    cfg.source = "file";
    cfg.ip = "10.0.0.2";
    QString err;
    CHECK(!aoi::loadCameraSettings(path, cfg, &err));
    CHECK(!err.isEmpty());
    CHECK(cfg.source == "file");
    CHECK(cfg.ip == "10.0.0.2");
}

static void testOutOfRangeValuesAreClamped() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("camera_settings.json");
    QFile f(path);
    CHECK(f.open(QIODevice::WriteOnly));
    f.write(R"({"source":"gigE","cropMode":7,"cropPct":0,"exposureUs":-5,"frameRateFps":0})");
    f.close();

    aoi::CameraConfig cfg;
    aoi::loadCameraSettings(path, cfg, nullptr);
    CHECK(cfg.source == "gigE");
    CHECK(cfg.cropMode == 0);        // invalid mode ignored -> default kept
    CHECK(cfg.cropPct == 1);         // clamped to 1..100
    CHECK(cfg.exposureUs == 200000); // negative ignored -> default kept
    CHECK(cfg.frameRateFps == 5.0);  // zero ignored -> default kept

    QFile f2(path);
    CHECK(f2.open(QIODevice::WriteOnly));
    f2.write(R"({"cropPct":500})");
    f2.close();
    aoi::loadCameraSettings(path, cfg, nullptr);
    CHECK(cfg.cropPct == 100);
}

static void testSettingsPathIsNextToExe() {
    const QString p = aoi::cameraSettingsPath();
    CHECK(p.endsWith(QStringLiteral("camera_settings.json")));
    CHECK(QDir(QCoreApplication::applicationDirPath()) == QFileInfo(p).absolutePath());
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    (void)app;
    testMissingFileKeepsDefaults();
    testRoundTrip();
    testCorruptFileLeavesConfigUntouched();
    testOutOfRangeValuesAreClamped();
    testSettingsPathIsNextToExe();
    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: CameraSettingsStore passed all checks\n");
    return 0;
}
