#include "TextRules.h"

#include <QPair>
#include <QRegularExpression>
#include <QVarLengthArray>
#include <QVector>

namespace {

// Drops trailing punctuation Tesseract likes to add ("BONX INC." vs "BONX INC").
QString trimTrailingPunct(QString s) {
    while (!s.isEmpty()) {
        const QChar c = s.at(s.size() - 1);
        if (c == QLatin1Char('.') || c == QLatin1Char(',') || c == QLatin1Char(';')
            || c == QLatin1Char(':')) {
            s.chop(1);
        } else {
            break;
        }
    }
    return s;
}

// Returns the non-empty lines of raw, each normalised.
QStringList normalizedLines(const QString& raw, bool ignoreTrailingPunct) {
    QStringList out;
    const QStringList lines =
        raw.split(QRegularExpression(QStringLiteral("[\r\n]+")));
    for (const QString& line : lines) {
        QString norm = normalizeText(line);
        if (ignoreTrailingPunct) norm = trimTrailingPunct(norm);
        if (!norm.isEmpty()) out << norm;
    }
    return out;
}

// OCR confusion pairs that may be repaired positionally, in either direction:
// the expected character and the character read in its place. Only these pairs
// are ever swapped - a real misprint signature (H instead of G, a missing
// character, a dropped full stop) is never repaired away.
bool isConfusable(QChar want, QChar got) {
    static const QPair<QChar, QChar> kPairs[] = {
        { QLatin1Char('I'), QLatin1Char('1') },
        { QLatin1Char('L'), QLatin1Char('1') },
        { QLatin1Char('O'), QLatin1Char('0') },
        { QLatin1Char('S'), QLatin1Char('5') },
        { QLatin1Char('B'), QLatin1Char('8') },
        { QLatin1Char('Z'), QLatin1Char('2') },
        { QLatin1Char('I'), QLatin1Char('|') },
    };
    for (const auto& p : kPairs) {
        if ((p.first == want && p.second == got) || (p.first == got && p.second == want)) {
            return true;
        }
    }
    return false;
}

int editDistance(const QString& a, const QString& b) {
    const int n = a.size();
    const int m = b.size();
    QVarLengthArray<int, 128> prev(m + 1);
    QVarLengthArray<int, 128> cur(m + 1);
    for (int j = 0; j <= m; ++j) prev[j] = j;
    for (int i = 1; i <= n; ++i) {
        cur[0] = i;
        for (int j = 1; j <= m; ++j) {
            const int cost = (a.at(i - 1) == b.at(j - 1)) ? 0 : 1;
            const int del = prev[j] + 1;
            const int ins = cur[j - 1] + 1;
            const int sub = prev[j - 1] + cost;
            cur[j] = qMin(qMin(del, ins), sub);
        }
        for (int j = 0; j <= m; ++j) prev[j] = cur[j];
    }
    return prev[m];
}

// 1.0 = identical, 0.0 = nothing in common.
double similarity(const QString& a, const QString& b) {
    const int maxLen = qMax(a.size(), b.size());
    if (maxLen == 0) return 1.0;
    return 1.0 - static_cast<double>(editDistance(a, b)) / static_cast<double>(maxLen);
}

// Minimum similarity for two lines to be considered the same line. Below this
// the expected line counts as "not detected" and the read line as "unexpected",
// instead of comparing two unrelated lines positionally.
constexpr double kMinLineSimilarity = 0.5;

struct Alignment {
    QVector<QPair<int, int>> pairs;   // (expected index, read index)
    QVector<int> missingExpected;     // expected lines no read line matched
    QVector<int> extraRead;           // read lines no expected line matched
};

// Order-preserving alignment so a single undetected line does not shift every
// following line onto its neighbour (the NG_02 false-mismatch cascade).
Alignment alignLines(const QStringList& expected, const QStringList& got) {
    const int n = expected.size();
    const int m = got.size();
    QVector<QVector<double>> sim(n, QVector<double>(m, 0.0));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < m; ++j) sim[i][j] = similarity(expected.at(i), got.at(j));
    }

    QVector<QVector<double>> dp(n + 1, QVector<double>(m + 1, 0.0));
    for (int i = 1; i <= n; ++i) {
        for (int j = 1; j <= m; ++j) {
            double best = qMax(dp[i - 1][j], dp[i][j - 1]);
            if (sim[i - 1][j - 1] >= kMinLineSimilarity) {
                best = qMax(best, dp[i - 1][j - 1] + sim[i - 1][j - 1]);
            }
            dp[i][j] = best;
        }
    }

    Alignment out;
    int i = n;
    int j = m;
    while (i > 0 || j > 0) {
        const bool canPair = (i > 0) && (j > 0) && sim[i - 1][j - 1] >= kMinLineSimilarity
            && qAbs(dp[i][j] - (dp[i - 1][j - 1] + sim[i - 1][j - 1])) < 1e-9;
        if (canPair) {
            out.pairs.prepend({ i - 1, j - 1 });
            --i;
            --j;
        } else if (i > 0 && (j == 0 || dp[i - 1][j] >= dp[i][j - 1])) {
            out.missingExpected.prepend(i - 1);
            --i;
        } else {
            out.extraRead.prepend(j - 1);
            --j;
        }
    }
    return out;
}

// Documents the first positional difference between got and want.
QString describeDifference(int lineNumber, const QString& got, const QString& want) {
    if (got.size() != want.size()) {
        return QStringLiteral("line %1: length %2 != %3 (got \"%4\" expected \"%5\")")
            .arg(lineNumber)
            .arg(got.size())
            .arg(want.size())
            .arg(got, want);
    }
    int pos = 0;
    while (pos < got.size() && got.at(pos) == want.at(pos)) ++pos;
    if (pos >= got.size()) return QString(); // identical
    return QStringLiteral("line %1 @%2 '%3' != '%4' (got \"%5\" expected \"%6\")")
        .arg(lineNumber)
        .arg(pos + 1)
        .arg(got.at(pos))
        .arg(want.at(pos))
        .arg(got, want);
}

}  // namespace

QString normalizeText(const QString& raw) {
    QString out;
    out.reserve(raw.size());
    for (const QChar c : raw) {
        if (c.isSpace()) continue;
        out.append(c.toUpper());
    }
    return out;
}

QString TextRuleResult::summary() const {
    if (!configured) return QStringLiteral("no rule");
    if (pass) {
        if (repairs.isEmpty()) return QStringLiteral("OK");
        return QStringLiteral("OK (%1 repair)").arg(repairs.size());
    }
    return QStringLiteral("NG (%1 line(s) off)").arg(problems.size());
}

TextRuleResult evaluateTextRules(const QString& raw, const TextRuleConfig& cfg) {
    TextRuleResult r;

    QStringList expected;
    for (const QString& line : cfg.expectedText) {
        QString norm = normalizeText(line);
        if (cfg.ignoreTrailingPunct) norm = trimTrailingPunct(norm);
        if (!norm.isEmpty()) expected << norm;
    }

    if (!expected.isEmpty()) {
        r.configured = true;
        const QStringList got = normalizedLines(raw, cfg.ignoreTrailingPunct);
        r.normalized = got.join(QLatin1Char('|'));

        const Alignment al = alignLines(expected, got);
        QStringList repairedLines = got;

        for (const auto& pair : al.pairs) {
            const int wantIndex = pair.first;
            const int gotIndex = pair.second;
            const QString want = expected.at(wantIndex);
            QString line = got.at(gotIndex);

            // Positional, bidirectional repair limited to the documented pairs.
            if (line != want && cfg.ambiguousFix && line.size() == want.size()) {
                for (int k = 0; k < line.size(); ++k) {
                    const QChar gotChar = line.at(k);
                    const QChar wantChar = want.at(k);
                    if (gotChar == wantChar) continue;
                    if (!isConfusable(wantChar, gotChar)) continue;
                    line[k] = wantChar;
                    r.repairs << QStringLiteral("line %1 @%2 %3->%4")
                                     .arg(wantIndex + 1)
                                     .arg(k + 1)
                                     .arg(gotChar)
                                     .arg(wantChar);
                }
            }
            repairedLines[gotIndex] = line;
            if (line == want) continue;

            r.pass = false;
            const QString detail = describeDifference(wantIndex + 1, line, want);
            if (!detail.isEmpty()) r.problems << detail;
        }

        for (int i : al.missingExpected) {
            r.pass = false;
            r.problems << QStringLiteral("line %1: not detected (expected \"%2\")")
                              .arg(i + 1)
                              .arg(expected.at(i));
        }
        for (int j : al.extraRead) {
            r.pass = false;
            r.problems << QStringLiteral("unexpected line %1: \"%2\"")
                              .arg(j + 1)
                              .arg(got.at(j));
        }

        r.lines = repairedLines;
        return r;
    }

    if (!cfg.format.trimmed().isEmpty()) {
        r.configured = true;
        r.normalized = normalizeText(raw);
        // A trailing full stop is an OCR artefact, not a serial character.
        QString value = cfg.ignoreTrailingPunct ? trimTrailingPunct(r.normalized) : r.normalized;
        const QRegularExpression rx(cfg.format);
        if (!rx.isValid()) {
            r.pass = false;
            r.problems << QStringLiteral("recipe format is not a valid regex: %1 (%2)")
                              .arg(cfg.format, rx.errorString());
        } else if (value.isEmpty()) {
            r.pass = false;
            r.problems << QStringLiteral("empty text, expected it to match %1").arg(cfg.format);
        } else if (!rx.match(value).hasMatch()) {
            r.pass = false;
            r.problems << QStringLiteral("value \"%1\" (len %2) does not match %3")
                              .arg(value)
                              .arg(value.size())
                              .arg(cfg.format);
        }
        r.lines << value;
        return r;
    }

    r.normalized = normalizeText(raw);
    return r;
}
