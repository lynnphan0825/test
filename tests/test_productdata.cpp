#include "ProductData.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

static void testEmptyOnStart() {
    ProductData d;
    CHECK(d.isEmpty());
    CHECK(d.count() == 0);
    CHECK(d.entries().isEmpty());
}

static void testLoadFromCsv() {
    QTemporaryDir tmp;
    CHECK(tmp.isValid());

    const QString path = tmp.filePath("products.csv");
    QFile f(path);
    CHECK(f.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream out(&f);
    out << "lot_id,product_id,expected_yield,note\n";
    out << "LOT-001,PCB-A,98,first lot\n";
    out << "LOT-002,PCB-B,95,\n";
    out << "LOT-003,PCB-A,99,third lot\n";
    out.flush();
    f.close();

    ProductData d;
    QString err;
    CHECK(d.loadFromCsv(path, &err));
    CHECK(err.isEmpty());
    CHECK(d.count() == 3);
    CHECK(d.entries()[0].lotId == "LOT-001");
    CHECK(d.entries()[0].productId == "PCB-A");
    CHECK(d.entries()[0].expectedYield == 98);
    CHECK(d.entries()[0].note == "first lot");
    CHECK(d.entries()[1].note.isEmpty());
    CHECK(d.lotIdAt(1) == "LOT-002");
}

static void testLoadMissingFile() {
    ProductData d;
    QString err = "x";
    CHECK(!d.loadFromCsv("/nonexistent/path/does-not-exist.csv", &err));
    CHECK(!err.isEmpty());
}

static void testHeaderCaseInsensitive() {
    QTemporaryDir tmp;
    const QString path = tmp.filePath("p.csv");
    QFile f(path);
    f.open(QIODevice::WriteOnly | QIODevice::Text);
    QTextStream out(&f);
    out << "LOT_ID,Product_ID,Expected_Yield\n";
    out << "LOT-X,PROD-X,80\n";
    f.close();

    ProductData d;
    CHECK(d.loadFromCsv(path));
    CHECK(d.count() == 1);
    CHECK(d.entries()[0].lotId == "LOT-X");
    CHECK(d.entries()[0].expectedYield == 80);
}

static void testClear() {
    ProductData d;
    d.clear();
    CHECK(d.isEmpty());
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    (void)argv;
    testEmptyOnStart();
    testLoadFromCsv();
    testLoadMissingFile();
    testHeaderCaseInsensitive();
    testClear();
    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: ProductData passed all checks\n");
    return 0;
}
