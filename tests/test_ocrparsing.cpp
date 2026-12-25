#include "OcrParsing.h"

#include <QCoreApplication>
#include <QString>

#include <cmath>
#include <cstdio>

// Parsing of Tesseract TSV + hOCR output: pure string logic, no OCR, no files.
static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

namespace {

const char* kTsv =
    "level\tpage_num\tblock_num\tpar_num\tline_num\tword_num\tleft\ttop\twidth\theight\tconf\ttext\n"
    "1\t1\t0\t0\t0\t0\t0\t0\t464\t78\t-1\t\n"
    "5\t1\t1\t1\t1\t1\t52\t22\t157\t34\t76.447548\tBONXINC.\n"
    "5\t1\t1\t1\t1\t2\t384\t29\t7\t5\t0\t~\n"
    "5\t1\t1\t1\t1\t3\t400\t20\t60\t30\t40\tFCC\n";

const char* kHocr =
    "  <span class='ocrx_word' id='word_1_1' title='bbox 52 22 209 56; x_wconf 76'>BONXINC.\n"
    "   <span class='ocrx_cinfo' id='lstm_choices_1_1_1'>\n"
    "    <span class='ocrx_cinfo' id='choice_1_1_1' title='x_confs 94.25724'>B</span>\n"
    "    <span class='ocrx_cinfo' id='choice_1_1_2' title='x_confs 0'>R</span></span>\n"
    "   <span class='ocrx_cinfo' id='lstm_choices_1_1_2'>\n"
    "    <span class='ocrx_cinfo' id='choice_1_1_7' title='x_confs 91.5'>O</span>\n"
    "    <span class='ocrx_cinfo' id='choice_1_1_8' title='x_confs 0'>Q</span></span>\n"
    "  </span>\n"
    "  <span class='ocrx_word' id='word_1_2' title='bbox 400 20 460 50; x_wconf 40'>FCC</span>\n";

void testParseTsv() {
    const QVector<OcrToken> tokens = parseTsvWords(QString::fromLatin1(kTsv));
    CHECK(tokens.size() == 3);
    if (tokens.size() == 3) {
        CHECK(tokens[0].text == QStringLiteral("BONXINC."));
        CHECK(std::fabs(tokens[0].wordConf - 76.447548) < 1e-4);
        CHECK(tokens[0].x == 52 && tokens[0].y == 22 && tokens[0].w == 157 && tokens[0].h == 34);
        CHECK(tokens[0].area() == 157 * 34);
        CHECK(tokens[1].text == QStringLiteral("~"));
        CHECK(tokens[1].wordConf == 0.0);
        CHECK(tokens[2].text == QStringLiteral("FCC"));
        CHECK(tokens[2].wordConf == 40.0);
    }
    CHECK(parseTsvWords(QStringLiteral("garbage\n\n5\t1\t2\n")).isEmpty());
}

void testParseHocr() {
    const QVector<HocrWord> words = parseHocrWords(QString::fromLatin1(kHocr));
    CHECK(words.size() == 2);
    if (words.size() == 2) {
        CHECK(words[0].text == QStringLiteral("BONXINC."));
        CHECK(words[0].wconf == 76.0);
        CHECK(words[0].chars.size() == 2);
        if (words[0].chars.size() == 2) {
            CHECK(words[0].chars[0].first == QChar('B'));
            CHECK(std::fabs(words[0].chars[0].second - 94.25724) < 1e-3);
            CHECK(words[0].chars[1].first == QChar('O'));
            CHECK(std::fabs(words[0].chars[1].second - 91.5) < 1e-3);
        }
        // No lstm_choices spans: every char inherits the word confidence.
        CHECK(words[1].text == QStringLiteral("FCC"));
        CHECK(words[1].chars.size() == 3);
        if (words[1].chars.size() == 3) CHECK(words[1].chars[0].second == 40.0);
    }
}

void testAttachAndFilter() {
    QVector<OcrToken> tokens = parseTsvWords(QString::fromLatin1(kTsv));
    const QVector<HocrWord> words = parseHocrWords(QString::fromLatin1(kHocr));
    attachCharConfs(tokens, words);
    CHECK(tokens[0].chars.size() == 2);   // positional match on "BONXINC."
    CHECK(tokens[2].chars.size() == 3);   // fallback by text on "FCC"

    OcrFilterOptions opts;
    opts.minConf = 60.0;
    opts.minAreaPx = 16;

    const FilteredOcrLine line = filterOcrTokens(tokens, opts);
    // "~" has area 7*5=35 >= 16 but word conf 0 and no char confs -> dropped.
    // "FCC" has word conf 40 and char mean 40 -> dropped.
    CHECK(line.text == QStringLiteral("BONXINC."));
    CHECK(line.droppedLog.size() == 2);
    CHECK(line.charConfLog.join(QLatin1Char(' ')) == QStringLiteral("B:94 O:92"));
    CHECK(line.minCharConf > 91.0 && line.minCharConf < 92.0);
    CHECK(line.meanCharConf > 92.0 && line.meanCharConf < 94.0);

    // A token with TSV word conf 0 but strong per-char confs is KEPT (Tesseract
    // reports 0 for correctly read out-of-dictionary strings).
    QVector<OcrToken> odd;
    OcrToken t;
    t.text = QStringLiteral("BN2A00333");
    t.wordConf = 0.0;
    t.w = 200;
    t.h = 40;
    t.chars = { { QChar('B'), 93.0 }, { QChar('N'), 90.0 }, { QChar('2'), 88.0 } };
    odd.push_back(t);
    const FilteredOcrLine kept = filterOcrTokens(odd, opts);
    CHECK(kept.text == QStringLiteral("BN2A00333"));
    CHECK(kept.droppedLog.isEmpty());
    CHECK(std::fabs(kept.meanCharConf - 90.3333) < 0.01);

    // Too small a bbox is dropped even with high confidence.
    QVector<OcrToken> speck;
    OcrToken s;
    s.text = QStringLiteral("-");
    s.wordConf = 95.0;
    s.w = 3;
    s.h = 5;
    speck.push_back(s);
    const FilteredOcrLine dropped = filterOcrTokens(speck, opts);
    CHECK(dropped.text.isEmpty());
    CHECK(dropped.droppedLog.size() == 1);
}

} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    testParseTsv();
    testParseHocr();
    testAttachAndFilter();

    if (fail) {
        std::fprintf(stderr, "FAILED %d check(s)\n", fail);
        return 1;
    }
    std::fprintf(stderr, "OK: OcrParsing passed all checks\n");
    return 0;
}
