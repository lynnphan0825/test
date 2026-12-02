#include "ProductData.h"

#include <QFile>
#include <QTextStream>

bool ProductData::loadFromCsv(const QString& path, QString* error) {
    clear();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = QString("cannot open %1").arg(path);
        return false;
    }
    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);

    QStringList header;
    bool firstLine = true;
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#')) continue;
        const QStringList cols = line.split(',', Qt::KeepEmptyParts);
        if (firstLine) {
            header = cols;
            for (auto& c : header) c = c.trimmed().toLower();
            firstLine = false;
            continue;
        }
        ProductEntry e;
        for (int i = 0; i < cols.size() && i < header.size(); ++i) {
            const QString key = header[i];
            const QString val = cols[i].trimmed();
            if (key == "lot_id" || key == "lot") e.lotId = val;
            else if (key == "product_id" || key == "product") e.productId = val;
            else if (key == "expected_yield" || key == "yield") e.expectedYield = val.toInt();
            else if (key == "note") e.note = val;
        }
        if (!e.lotId.isEmpty() || !e.productId.isEmpty()) entries_.push_back(e);
    }

    if (entries_.isEmpty() && error) *error = "no rows parsed";
    return !entries_.isEmpty();
}

void ProductData::clear() { entries_.clear(); }

QString ProductData::lotIdAt(int row) const {
    if (row < 0 || row >= entries_.size()) return {};
    return entries_[row].lotId;
}

QString ProductData::summary() const {
    if (entries_.isEmpty()) return "--";
    return QString("%1 rows").arg(entries_.size());
}
