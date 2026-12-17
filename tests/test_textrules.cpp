#include "TextRules.h"

#include <QStringList>

#include <cstdio>

static int fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); ++fail; } } while (0)

// The canonical label text supplied by the customer. Line 2 is the only line
// where an OCR I -> 1 repair is allowed.
static TextRuleConfig textBlockConfig() {
    TextRuleConfig cfg;
    cfg.expectedText = QStringList{
        QStringLiteral("BONX INC"),
        QStringLiteral("BN2-MBK1"),
        QStringLiteral("3.7V 188 mAh 0.70 wh"),
        QStringLiteral("Made in Vietnam"),
        QStringLiteral("FCC ID : 2AJZGBN2"),
    };
    cfg.ambiguousFix = true;
    return cfg;
}

static TextRuleConfig serialConfig() {
    TextRuleConfig cfg;
    cfg.format = QStringLiteral("^BN[A-Z0-9]{7}$");
    return cfg;
}

static void testTextBlockGolden() {
    // What the real camera actually produced on the golden sample, plus the
    // I -> 1 confusion on line 2.
    const QString ocr = QStringLiteral(
        "BONX INC.\n"
        "BN2-MBKI\n"
        "3.7 V 188 mAh 0.70 wh\n"
        "Made in Vietnam\n"
        "FCC ID : 2AJZHBN2\n");

    const TextRuleResult r = evaluateTextRules(ocr, textBlockConfig());
    CHECK(r.configured);
    CHECK(!r.pass);                       // line 5 really is wrong (H instead of G)
    // The trailing '.' on line 1 is an OCR artefact and is ignored by default, so
    // the only problem left is line 5.
    CHECK(r.problems.size() == 1);
    CHECK(!r.repairs.isEmpty());          // but the I -> 1 repair must be logged
    CHECK(r.repairs.first().contains(QStringLiteral("line 2 @8 I->1")));
    if (r.problems.size() == 1) {
        CHECK(r.problems.first().contains(QStringLiteral("line 5 @11 'H' != 'G'")));
    }
    // The repaired lines are what productName/fccId get parsed from, so line 2
    // must already carry the repaired '1' while the raw value keeps the OCR text.
    CHECK(r.lines.size() == 5);
    if (r.lines.size() == 5) {
        CHECK(r.lines.at(1) == QStringLiteral("BN2-MBK1"));
        CHECK(r.lines.at(4) == QStringLiteral("FCCID:2AJZHBN2"));
    }
    CHECK(r.normalized.contains(QStringLiteral("BN2-MBKI")));
}

static void testTrailingPunctuationTolerance() {
    // Tesseract appends a '.' to the first line on the real sample. Ignored by
    // default, but a recipe can demand the punctuation be printed.
    const QString ocr = QStringLiteral(
        "BONX INC.\n"
        "BN2-MBK1\n"
        "3.7 V 188 mAh 0.70 wh\n"
        "Made in Vietnam\n"
        "FCC ID : 2AJZGBN2\n");

    TextRuleConfig lax = textBlockConfig();
    CHECK(lax.ignoreTrailingPunct);
    const TextRuleResult ok = evaluateTextRules(ocr, lax);
    CHECK(ok.pass);
    CHECK(ok.problems.isEmpty());

    TextRuleConfig strict = textBlockConfig();
    strict.ignoreTrailingPunct = false;
    const TextRuleResult ng = evaluateTextRules(ocr, strict);
    CHECK(!ng.pass);
    CHECK(!ng.problems.isEmpty());
    CHECK(ng.problems.first().contains(QStringLiteral("line 1")));
}

static void testTextBlockSpacingAndCaseIgnored() {
    // OCR spacing/case jitter must not fail a line (0.70 wh vs 0.70wH).
    const QString ocr = QStringLiteral(
        "bonx inc\n"
        "bn2-mbk1\n"
        "3.7V 188mAh 0.70wH\n"
        "made in   vietnam\n"
        "fcc id: 2ajzgbn2\n");
    const TextRuleResult r = evaluateTextRules(ocr, textBlockConfig());
    CHECK(r.pass);
    CHECK(r.repairs.isEmpty());
}

static void testTextBlockWrongCharOnOtherLine() {
    // A real misread the rules must NOT repair: G read as H.
    const QString ocr = QStringLiteral(
        "BONX INC\n"
        "BN2-MBK1\n"
        "3.7V 188 mAh 0.70 wh\n"
        "Made in Vietnam\n"
        "FCC ID : 2AJZHBN2\n");
    const TextRuleResult r = evaluateTextRules(ocr, textBlockConfig());
    CHECK(!r.pass);
    CHECK(r.repairs.isEmpty());
    CHECK(r.problems.first().contains(QStringLiteral("line 5 @11 'H' != 'G'")));
}

static void testTextBlockBidirectionalRepair() {
    // The same documented pair is repaired in both directions: a digit read where
    // a letter is expected ("BONX 1NC" -> "BONX INC") and the digit-one confusions
    // in the FCC line ("FCC1D" -> "FCCID").
    const QString letterPosition = QStringLiteral(
        "BONX 1NC\n"
        "BN2-MBK1\n"
        "3.7V 188 mAh 0.70 wh\n"
        "Made in Vietnam\n"
        "FCC ID : 2AJZGBN2\n");
    const TextRuleResult a = evaluateTextRules(letterPosition, textBlockConfig());
    CHECK(a.pass);
    CHECK(a.repairs.size() == 1);
    CHECK(a.repairs.first().contains(QStringLiteral("line 1 @5 1->I")));
    if (a.lines.size() == 5) CHECK(a.lines.first() == QStringLiteral("BONXINC"));

    const QString fccDigit = QStringLiteral(
        "BONX INC\n"
        "BN2-MBK1\n"
        "3.7V 188 mAh 0.70 wh\n"
        "Made in Vietnam\n"
        "FCC 1D : 2AJZGBN2\n");
    const TextRuleResult b = evaluateTextRules(fccDigit, textBlockConfig());
    CHECK(b.pass);
    CHECK(b.repairs.size() == 1);
    CHECK(b.repairs.first().contains(QStringLiteral("line 5 @4 1->I")));

    // A character outside the pair table is never repaired: 2 is not a
    // documented confusion for I, so this must stay a real mismatch.
    const QString notAPair = QStringLiteral(
        "BONX 2NC\n"
        "BN2-MBK1\n"
        "3.7V 188 mAh 0.70 wh\n"
        "Made in Vietnam\n"
        "FCC ID : 2AJZGBN2\n");
    const TextRuleResult c = evaluateTextRules(notAPair, textBlockConfig());
    CHECK(!c.pass);
    CHECK(c.repairs.isEmpty());
    CHECK(c.problems.first().contains(QStringLiteral("line 1")));
}

static void testTextBlockMissingLine() {
    const QString ocr = QStringLiteral(
        "BONX INC\n"
        "BN2-MBK1\n"
        "3.7V 188 mAh 0.70 wh\n"
        "Made in Vietnam\n");
    const TextRuleResult r = evaluateTextRules(ocr, textBlockConfig());
    CHECK(!r.pass);
    // One clear message instead of a line-count mismatch plus four shifted
    // comparisons: the four detected lines are still matched to their own
    // expected lines.
    CHECK(r.problems.size() == 1);
    if (r.problems.size() == 1) {
        CHECK(r.problems.first().contains(QStringLiteral("line 5: not detected")));
    }
}

static void testTextBlockNoCascadeWhenFirstLineMissing() {
    // Shape of the NG_02 sample: the first line was printed too faint to read, so
    // OCR returned the four remaining lines. They must NOT be compared against
    // their neighbours (that produced four false mismatches before).
    const QString ocr = QStringLiteral(
        "BN2-MBKI\n"
        "3.7 V 188 mAh 0.70 wh\n"
        "ADEINVIETNAM\n"
        "FCCD:2AJZGBN2\n");
    const TextRuleResult r = evaluateTextRules(ocr, textBlockConfig());
    CHECK(!r.pass);
    CHECK(r.problems.size() == 3);
    bool sawMissing = false;
    bool sawLine2 = false;
    for (const QString& p : r.problems) {
        if (p.contains(QStringLiteral("line 1: not detected"))) sawMissing = true;
        if (p.contains(QStringLiteral("line 2"))) sawLine2 = true;
    }
    CHECK(sawMissing);
    CHECK(!sawLine2);              // line 2 matched (and repaired) instead of cascading
    if (r.lines.size() == 4) {
        CHECK(r.lines.at(0) == QStringLiteral("BN2-MBK1"));   // repaired in place
    }
}

static void testTextBlockEmptyOcr() {
    const TextRuleResult r = evaluateTextRules(QString(), textBlockConfig());
    CHECK(!r.pass);
    CHECK(!r.problems.isEmpty());
}

static void testNoRuleKeepsLegacyBehaviour() {
    // A field with no expectedText and no format must always pass: this is what
    // every other text field in every existing recipe relies on.
    const TextRuleResult r = evaluateTextRules(QStringLiteral("anything at all"), TextRuleConfig{});
    CHECK(!r.configured);
    CHECK(r.pass);
    CHECK(r.normalized == QStringLiteral("ANYTHINGATALL"));
}

static void testSerialFormat() {
    const TextRuleResult ok = evaluateTextRules(QStringLiteral("BN2A00333"), serialConfig());
    CHECK(ok.configured);
    CHECK(ok.pass);
    CHECK(ok.normalized == QStringLiteral("BN2A00333"));
    CHECK(ok.lines.size() == 1);
    if (ok.lines.size() == 1) CHECK(ok.lines.first() == QStringLiteral("BN2A00333"));

    // Lower case is normalised before the check.
    CHECK(evaluateTextRules(QStringLiteral("bn2a00333"), serialConfig()).pass);

    // 6 characters: what the inverted crop produced on the PC.
    const TextRuleResult shortValue = evaluateTextRules(QStringLiteral("A00333"), serialConfig());
    CHECK(!shortValue.pass);
    CHECK(shortValue.problems.first().contains(QStringLiteral("len 6")));

    // 8 characters.
    CHECK(!evaluateTextRules(QStringLiteral("BN2A0033"), serialConfig()).pass);

    // Right length, wrong prefix.
    CHECK(!evaluateTextRules(QStringLiteral("AA2A00333"), serialConfig()).pass);

    // A special character is not allowed anywhere after the prefix.
    CHECK(!evaluateTextRules(QStringLiteral("BN2A0033-"), serialConfig()).pass);

    // I is a legal character inside a serial: no repair, no rejection.
    CHECK(evaluateTextRules(QStringLiteral("BN2I00333"), serialConfig()).pass);

    // A trailing full stop is an OCR artefact: tolerated by default, rejected
    // when the recipe asks for an exact value.
    CHECK(evaluateTextRules(QStringLiteral("BN2A00333."), serialConfig()).pass);
    TextRuleConfig strictSerial = serialConfig();
    strictSerial.ignoreTrailingPunct = false;
    CHECK(!evaluateTextRules(QStringLiteral("BN2A00333."), strictSerial).pass);
}

static void testInvalidFormatRegex() {
    TextRuleConfig cfg;
    cfg.format = QStringLiteral("^BN[A-Z0-9");    // unbalanced brace
    const TextRuleResult r = evaluateTextRules(QStringLiteral("BN2A00333"), cfg);
    CHECK(!r.pass);
    CHECK(r.problems.first().contains(QStringLiteral("not a valid regex")));
}

static void testExpectedTextWinsOverFormat() {
    // If a recipe carries both, the canonical lines are the stricter intent.
    TextRuleConfig cfg = textBlockConfig();
    cfg.format = QStringLiteral("^X$");
    const QString ocr = QStringLiteral(
        "BONX INC\nBN2-MBK1\n3.7V 188 mAh 0.70 wh\nMade in Vietnam\nFCC ID : 2AJZGBN2\n");
    CHECK(evaluateTextRules(ocr, cfg).pass);
}

int main() {
    testTextBlockGolden();
    testTrailingPunctuationTolerance();
    testTextBlockSpacingAndCaseIgnored();
    testTextBlockWrongCharOnOtherLine();
    testTextBlockBidirectionalRepair();
    testTextBlockMissingLine();
    testTextBlockNoCascadeWhenFirstLineMissing();
    testTextBlockEmptyOcr();
    testNoRuleKeepsLegacyBehaviour();
    testSerialFormat();
    testInvalidFormatRegex();
    testExpectedTextWinsOverFormat();

    if (fail == 0) {
        std::fprintf(stderr, "test_textrules: all checks passed\n");
        return 0;
    }
    std::fprintf(stderr, "test_textrules: %d check(s) failed\n", fail);
    return 1;
}
