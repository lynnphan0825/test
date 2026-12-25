#include "OcrParsing.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>

namespace {

QString decodeEntities(QString s) {
    if (!s.contains(QLatin1Char('&'))) return s;
    s.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    s.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    s.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    s.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    s.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    s.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
    s.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    return s;
}

} // namespace

double OcrToken::charMean() const {
    double sum = 0.0;
    int n = 0;
    for (const auto& c : chars) {
        if (c.first.isSpace()) continue;
        sum += c.second;
        ++n;
    }
    return n > 0 ? sum / static_cast<double>(n) : -1.0;
}

QVector<OcrToken> parseTsvWords(const QString& tsv) {
    QVector<OcrToken> tokens;
    const QStringList lines = tsv.split(QLatin1Char('\n'));
    for (QString line : lines) {
        if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
        if (line.isEmpty()) continue;
        const QStringList parts = line.split(QLatin1Char('\t'));
        if (parts.size() != 12) continue;
        if (parts[0] == QLatin1String("level")) continue;
        bool ok = false;
        const int level = parts[0].toInt(&ok);
        if (!ok || level != 5) continue;
        OcrToken tok;
        tok.wordConf = parts[10].toDouble(&ok);
        bool okL = false, okT = false, okW = false, okH = false;
        tok.x = parts[6].toInt(&okL);
        tok.y = parts[7].toInt(&okT);
        tok.w = parts[8].toInt(&okW);
        tok.h = parts[9].toInt(&okH);
        const QString text = parts[11].trimmed();
        if (text.isEmpty()) continue;
        tok.text = text;
        tokens.push_back(tok);
    }
    return tokens;
}

QVector<HocrWord> parseHocrWords(const QString& hocr) {
    static const QRegularExpression reWconf(QStringLiteral("x_wconf\\s+(-?\\d+)"));
    static const QRegularExpression reWtext(QStringLiteral("x_wconf\\s+-?\\d+'>([^<\\n]*)"));
    static const QRegularExpression reChoice(
        QStringLiteral("id='lstm_choices_[^']*'>\\s*<span class='ocrx_cinfo'[^>]*"
                       "title='x_confs ([\\d.]+)'>(.*?)</span>"),
        QRegularExpression::DotMatchesEverythingOption);

    QVector<HocrWord> words;
    const QStringList chunks = hocr.split(QStringLiteral("<span class='ocrx_word'"));
    for (int ci = 1; ci < chunks.size(); ++ci) {
        const QString& chunk = chunks.at(ci);
        const auto mConf = reWconf.match(chunk);
        const auto mText = reWtext.match(chunk);
        if (!mConf.hasMatch() || !mText.hasMatch()) continue;
        const QString text = decodeEntities(mText.captured(1)).trimmed();
        if (text.isEmpty()) continue;

        HocrWord w;
        w.text = text;
        w.wconf = mConf.captured(1).toDouble();

        bool anyChoice = false;
        auto it = reChoice.globalMatch(chunk);
        while (it.hasNext()) {
            const auto m = it.next();
            const QString ch = decodeEntities(m.captured(2));
            if (ch.isEmpty()) continue;
            anyChoice = true;
            // One entry per character; an entity decoded to one char.
            w.chars.push_back({ ch.at(0), m.captured(1).toDouble() });
        }
        if (!anyChoice) {
            for (const QChar ch : text) w.chars.push_back({ ch, w.wconf });
        }
        words.push_back(w);
    }
    return words;
}

void attachCharConfs(QVector<OcrToken>& tokens, const QVector<HocrWord>& words) {
    QHash<QString, QVector<int>> byText;
    for (int i = 0; i < words.size(); ++i) byText[words[i].text].push_back(i);

    for (int i = 0; i < tokens.size(); ++i) {
        OcrToken& tok = tokens[i];
        if (i < words.size() && words[i].text == tok.text) {
            tok.chars = words[i].chars;
            continue;
        }
        auto it = byText.find(tok.text);
        if (it != byText.end() && !it.value().isEmpty()) {
            tok.chars = words[it.value().front()].chars;
            it.value().removeFirst();
        }
    }
}

FilteredOcrLine filterOcrTokens(const QVector<OcrToken>& tokens, const OcrFilterOptions& opts) {
    FilteredOcrLine out;
    QStringList keptTexts;
    QVector<QPair<QChar, double>> keptChars;

    for (const OcrToken& tok : tokens) {
        const double cmean = tok.charMean();
        const bool strongConf = tok.wordConf >= opts.minConf || (cmean >= 0.0 && cmean >= opts.minConf);
        if (tok.area() >= opts.minAreaPx && strongConf) {
            keptTexts << tok.text;
            keptChars += tok.chars;
        }
        else {
            const QString avg = cmean >= 0.0 ? QString::number(qRound(cmean)) : QStringLiteral("-");
            out.droppedLog << QStringLiteral("%1(w=%2,cavg=%3,%4x%5)")
                                  .arg(tok.text)
                                  .arg(qRound(tok.wordConf))
                                  .arg(avg)
                                  .arg(tok.w)
                                  .arg(tok.h);
        }
    }
    out.text = keptTexts.join(QLatin1Char(' '));

    double minCh = 0.0;
    double sumCh = 0.0;
    int nCh = 0;
    for (const auto& c : keptChars) {
        if (c.first.isSpace()) continue;
        out.charConfLog << QStringLiteral("%1:%2").arg(c.first).arg(qRound(c.second));
        if (nCh == 0 || c.second < minCh) minCh = c.second;
        sumCh += c.second;
        ++nCh;
    }
    if (nCh > 0) {
        out.minCharConf = minCh;
        out.meanCharConf = sumCh / static_cast<double>(nCh);
    }
    return out;
}
