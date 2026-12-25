#pragma once

#include <QChar>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

// Parsing and filtering of Tesseract's TSV + hOCR output.
//
// TSV gives the word boxes and the word confidence; hOCR with
// `-c lstm_choice_mode=2` gives the per-character confidences (x_confs).
// Tesseract reports word conf = 0 for correctly read tokens that are not in
// its dictionary (product name, random serial), so a token is kept when its
// bbox is big enough AND either the TSV word confidence or the mean non-space
// character confidence reaches minConf.

struct OcrToken {
    QString text;
    double wordConf = 0.0; // TSV word confidence (0..100)
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    QVector<QPair<QChar, double>> chars; // per-character confidences (hOCR)

    // Mean confidence of the non-space characters, -1 when there are none.
    double charMean() const;
    int area() const { return w * h; }
};

QVector<OcrToken> parseTsvWords(const QString& tsv);

struct HocrWord {
    QString text;
    double wconf = 0.0;
    QVector<QPair<QChar, double>> chars;
};

QVector<HocrWord> parseHocrWords(const QString& hocr);

// Copies the hOCR per-character confidences onto the TSV tokens (same order
// when the text matches, otherwise first unused word with the same text).
void attachCharConfs(QVector<OcrToken>& tokens, const QVector<HocrWord>& words);

struct OcrFilterOptions {
    double minConf = 60.0;
    int minAreaPx = 16;
};

struct FilteredOcrLine {
    QString text;            // kept token texts joined with a space
    QStringList charConfLog; // "B:94", "N:96", ...
    QStringList droppedLog;  // "D(w=0,cavg=46,31x32)", ...
    double minCharConf = 0.0;
    double meanCharConf = 0.0;
};

FilteredOcrLine filterOcrTokens(const QVector<OcrToken>& tokens,
                                const OcrFilterOptions& opts = {});
