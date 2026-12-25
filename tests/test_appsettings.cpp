#include "AppSettingsStore.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

static void writeFile(const QString& path, const QByteArray& bytes) {
    QFile f(path);
    CHECK(f.open(QIODevice::WriteOnly));
    f.write(bytes);
    f.close();
}

static void testMissingFileKeepsDefaults() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("app_settings.json");

    AppSettings s;
    QString err = "sentinel";
    CHECK(!loadAppSettings(path, s, &err));
    CHECK(err.isEmpty());
    CHECK(s.capturingDelayMs == 400);
}

static void testParseAndDefaultKey() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("app_settings.json");

    writeFile(path, R"({"capturingDelayMs": 150})");
    AppSettings s;
    QString err;
    CHECK(loadAppSettings(path, s, &err));
    CHECK(err.isEmpty());
    CHECK(s.capturingDelayMs == 150);

    // File without the key: default 400 stays.
    writeFile(path, R"({"somethingElse": true})");
    AppSettings s2;
    CHECK(loadAppSettings(path, s2, &err));
    CHECK(s2.capturingDelayMs == 400);
}

static void testOutOfRangeClamped() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("app_settings.json");

    writeFile(path, R"({"capturingDelayMs": -50})");
    AppSettings s;
    CHECK(loadAppSettings(path, s, nullptr));
    CHECK(s.capturingDelayMs == 0);

    writeFile(path, R"({"capturingDelayMs": 99999})");
    CHECK(loadAppSettings(path, s, nullptr));
    CHECK(s.capturingDelayMs == 5000);
}

static void testCorruptLeavesSettingsUntouched() {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const QString path = dir.filePath("app_settings.json");
    writeFile(path, "{ not json");

    AppSettings s;
    s.capturingDelayMs = 123;
    QString err;
    CHECK(!loadAppSettings(path, s, &err));
    CHECK(!err.isEmpty());
    CHECK(s.capturingDelayMs == 123);
}

static void testPathEndsWithAppSettingsJson() {
    CHECK(appSettingsPath().endsWith(QStringLiteral("app_settings.json")));
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    (void)app;
    testMissingFileKeepsDefaults();
    testParseAndDefaultKey();
    testOutOfRangeClamped();
    testCorruptLeavesSettingsUntouched();
    testPathEndsWithAppSettingsJson();
    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: AppSettingsStore passed all checks\n");
    return 0;
}
