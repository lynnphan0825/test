#pragma once

#include <QString>
#include <QStringList>

// Validation rules for OCR text fields. Everything is driven by the recipe, so a
// new product or a new wording is a data change and never a code change.
//
//   expectedText : every line the field must produce, in order. Comparison
//                  ignores case and all whitespace, because OCR spacing jumps
//                  around; only documented OCR confusions get repaired.
//   format       : full-match regular expression for variable fields such as
//                  the serial id (e.g. ^BN[A-Z0-9]{7}$).
//
// A field with neither key keeps the legacy behaviour (readable text = pass).
struct TextRuleConfig {
    QStringList expectedText;
    QString format;
    // Repair an OCR confusion only where the expected text proves the character
    // must be a digit (currently I and | -> 1). Never used on a field without
    // expectedText, because nothing there proves what the truth is.
    bool ambiguousFix = true;
    // Drop trailing punctuation (. , ; :) from each line before comparing. Set to
    // false when the wording itself ends in punctuation and that must be checked.
    bool ignoreTrailingPunct = true;
};

struct TextRuleResult {
    bool pass = true;
    bool configured = false; // false: field has no rule, nothing was checked
    QString normalized;      // upper-case, whitespace removed - the value MES sees
    // Same lines as `normalized` but with the documented repairs applied. This is
    // what downstream parsing (productName / fccId) must read, so a repaired
    // serial line never leaks the raw OCR confusion into the result.
    QStringList lines;
    QStringList repairs;     // "line 2 @8 I->1"
    QStringList problems;    // one entry per mismatch, ready for the log

    // Short one-line verdict for the log.
    QString summary() const;
};

// Upper-cases and drops every whitespace character.
QString normalizeText(const QString& raw);

// Splits raw on line breaks (blank lines dropped), then applies the configured
// rules in order: expectedText first, otherwise format.
TextRuleResult evaluateTextRules(const QString& raw, const TextRuleConfig& cfg);
