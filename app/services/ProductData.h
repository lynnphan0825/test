#pragma once

#include <QString>
#include <QVector>

struct ProductEntry {
    QString lotId;
    QString productId;
    int expectedYield = 100;
    QString note;
};

class ProductData {
public:
    bool loadFromCsv(const QString& path, QString* error = nullptr);

    const QVector<ProductEntry>& entries() const { return entries_; }
    bool isEmpty() const { return entries_.isEmpty(); }
    int count() const { return entries_.size(); }
    void clear();

    QString lotIdAt(int row) const;
    QString summary() const;

private:
    QVector<ProductEntry> entries_;
};
