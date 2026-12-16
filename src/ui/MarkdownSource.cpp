#include "ui/MarkdownSource.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace {

// {#id .classe cle=valeur}, longueurs bornées : une ligne piégée reste rapide à lire.
const QString Attributes = QStringLiteral(
    R"(\{\s{0,9}(?:[#.][\w:.-]{1,99}|[\w-]{1,99}=(?:"[^"]{0,200}"|[^\s"}]{1,200}))(?:\s{1,9}(?:[#.][\w:.-]{1,99}|[\w-]{1,99}=(?:"[^"]{0,200}"|[^\s"}]{1,200}))){0,20}\s{0,9}\})");

// « 8cm », « 50% », « 300 »… en fragment d'adresse : pixels, ou pourcentage de la page.
QString widthFragment(const QString &attributes)
{
    static const QRegularExpression re(QStringLiteral(R"(\bwidth="?(\d{1,5}(?:\.\d{1,4})?)\s?(cm|mm|in|px|%)?["\s}])"));
    const QRegularExpressionMatch m = re.match(attributes);
    if (!m.hasMatch())
        return {};
    const double value = m.captured(1).toDouble();
    const QString unit = m.captured(2);
    if (unit == QLatin1String("%"))
        return QStringLiteral("#wp=%1").arg(qRound(value));
    const double scale = unit == QLatin1String("cm") ? 96 / 2.54
                         : unit == QLatin1String("mm") ? 96 / 25.4
                         : unit == QLatin1String("in") ? 96 : 1;
    return QStringLiteral("#w=%1").arg(qRound(value * scale));
}

// Morceau de ligne sans code : images et attributs.
QString prepareText(const QString &text)
{
    static const QRegularExpression image(
        QStringLiteral(R"((?<!\\)!\[([^\]\[]{0,500})\]\((<[^<>]{1,1000}>|[^\s()<>]{1,1000})([^()]{0,300})\)()") + Attributes
        + QStringLiteral(")?"));
    static const QRegularExpression link(QStringLiteral(R"((\[[^\]\[]{1,500}\]\([^()]{1,1000}\)))") + Attributes);
    static const QRegularExpression span(QStringLiteral(R"((?<![!\\])\[([^\]\[]{1,500})\])") + Attributes);

    QString out = text;
    if (out.contains(QLatin1String("!["))) {
        QString done;
        qsizetype last = 0;
        for (auto it = image.globalMatch(out); it.hasNext();) {
            const QRegularExpressionMatch m = it.next();
            done += QStringView(out).mid(last, m.capturedStart() - last);
            last = m.capturedEnd();
            QString target = m.captured(2);
            if (const QString width = widthFragment(m.captured(4)); !width.isEmpty()) {
                const bool angle = target.startsWith(QLatin1Char('<'));
                if (angle)
                    target = target.mid(1, target.size() - 2);
                target = target.section(QLatin1Char('#'), 0, 0) + width;
                if (angle)
                    target = QLatin1Char('<') + target + QLatin1Char('>');
            }
            const QString alt = m.captured(1).trimmed().isEmpty() ? QStringLiteral("image") : m.captured(1);
            done += QStringLiteral("![") + alt + QStringLiteral("](") + target + m.captured(3) + QLatin1Char(')');
        }
        out = done + out.mid(last);
    }
    if (out.contains(QLatin1Char('{')) && out.contains(QLatin1Char('['))) {
        out.replace(link, QStringLiteral("\\1"));
        out.replace(span, QStringLiteral("\\1"));
    }
    return out;
}

// Ligne hors bloc de code : les passages `entre accents graves` restent tels quels.
QString prepareLine(const QString &line)
{
    static const QRegularExpression leading(QStringLiteral("^") + Attributes);
    static const QRegularExpression heading(QStringLiteral(R"(^( {0,3}#{1,6}\s.*?)\s*)") + Attributes
                                            + QStringLiteral(R"(\s*$)"));
    if (!line.contains(QLatin1Char('{')) && !line.contains(QLatin1String("![")))
        return line;
    QString text = line;
    if (const QRegularExpressionMatch m = heading.match(line); m.hasMatch())
        text = m.captured(1);
    QString out;
    qsizetype pos = 0;
    while (pos < text.size()) {
        const qsizetype tick = text.indexOf(QLatin1Char('`'), pos);
        if (tick < 0)
            break;
        qsizetype end = tick;
        while (end < text.size() && text.at(end) == QLatin1Char('`'))
            ++end;
        const QString marks = text.mid(tick, end - tick);
        const qsizetype close = text.indexOf(marks, end);
        if (close < 0)
            break;
        out += prepareText(text.mid(pos, tick - pos));
        pos = close + marks.size();
        out += QStringView(text).mid(tick, pos - tick);
        if (pos < text.size() && text.at(pos) == QLatin1Char('{'))   // `x = 1`{.python}
            pos += leading.matchView(QStringView(text).mid(pos)).capturedLength();
    }
    return out + prepareText(text.mid(pos));
}

// Début d'un commentaire hors `code`, à partir de from ; -1 : aucun.
qsizetype commentStart(const QString &line, qsizetype from)
{
    for (qsizetype i = from; i < line.size(); ++i) {
        if (line.at(i) == QLatin1Char('`')) {
            qsizetype end = i;
            while (end < line.size() && line.at(end) == QLatin1Char('`'))
                ++end;
            const qsizetype close = line.indexOf(line.mid(i, end - i), end);
            if (close < 0)
                return line.indexOf(QLatin1String("<!--"), end);
            i = close + (end - i) - 1;
        } else if (line.at(i) == QLatin1Char('<') && QStringView(line).mid(i).startsWith(QLatin1String("<!--"))
                   && (i == 0 || line.at(i - 1) != QLatin1Char('\\'))) {
            return i;
        }
    }
    return -1;
}

// « {.corrige #c03-2} » ou « corrige » : « corrige · c03-2 ».
QString divLabel(const QString &attributes)
{
    static const QRegularExpression name(QStringLiteral(R"((?:^|[\s{])[#.]?([\w:-]+)(?=[\s}]|$))"));
    QStringList names;
    for (auto it = name.globalMatch(attributes); it.hasNext();)
        names << it.next().captured(1);
    return names.join(QStringLiteral(" · "));
}

} // namespace

QString MarkdownSource::prepare(const QString &markdown)
{
    static const QRegularExpression fence(
        QStringLiteral(R"(^(\s*(?:>\s?)*(?:(?:[-*+]|\d{1,9}[.)])\s+)?)(`{3,}|~{3,})(.*)$)"));
    static const QRegularExpression fenceClass(QStringLiteral(R"(^\s*\{[^{}.]{0,200}\.([\w+-]{1,50})[^{}]{0,500}\}\s*$)"));
    static const QRegularExpression divOpen(
        QStringLiteral(R"(^ {0,3}:{3,}\s*(\{[^{}]{1,500}\}|[\w-]{1,100})\s*:*\s*$)"));
    static const QRegularExpression divClose(QStringLiteral(R"(^ {0,3}:{3,}\s*$)"));
    static const QRegularExpression listItem(QStringLiteral(R"(^\s*(?:[-*+]|\d{1,9}[.)])\s)"));

    QString source = markdown;
    source.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    source.remove(DivOpen).remove(DivClose);
    const QStringList lines = source.split(QLatin1Char('\n'));
    QStringList out;
    out.reserve(lines.size());

    qsizetype i = 0;
    // En-tête YAML : Qt le retire lui-même.
    if (lines.first().trimmed() == QLatin1String("---")) {
        for (qsizetype end = 1; end < lines.size(); ++end) {
            const QString mark = lines.at(end).trimmed();
            if (mark != QLatin1String("---") && mark != QLatin1String("..."))
                continue;
            out = lines.mid(0, end + 1);
            i = end + 1;
            break;
        }
    }

    QString openFence;          // marques du bloc de code ouvert ; vide : aucun
    bool quotedFence = false;
    bool inList = false;
    bool previousBlank = true;
    int depth = 0;              // ::: ouverts
    qsizetype lastClose = lines.size();   // dernière ligne contenant « --> »
    while (--lastClose >= 0 && !lines.at(lastClose).contains(QLatin1String("-->"))) {}

    for (; i < lines.size(); ++i) {
        QString line = lines.at(i);
        const QRegularExpressionMatch mark = fence.match(line);
        if (!openFence.isEmpty()) {
            const bool quoteEnded = quotedFence && !line.trimmed().startsWith(QLatin1Char('>'));
            if (!quoteEnded) {
                if (mark.hasMatch() && mark.captured(2).startsWith(openFence) && mark.captured(3).trimmed().isEmpty())
                    openFence.clear();
                out << line;
                previousBlank = false;
                continue;
            }
            openFence.clear();
        }

        const bool blank = line.trimmed().isEmpty();
        if (listItem.match(line).hasMatch())
            inList = true;
        else if (!blank && previousBlank && !line.at(0).isSpace())
            inList = false;
        const bool indentedCode = !blank && !inList && previousBlank
                                  && (line.startsWith(QLatin1String("    ")) || line.startsWith(QLatin1Char('\t')));
        if (indentedCode) {   // la suite du bloc compte aussi comme du code
            out << line;
            continue;
        }
        if (mark.hasMatch() && !(mark.captured(2).startsWith(QLatin1Char('`')) && mark.captured(3).contains(QLatin1Char('`')))) {
            openFence = mark.captured(2);
            quotedFence = mark.captured(1).contains(QLatin1Char('>'));
            const QRegularExpressionMatch info = fenceClass.match(mark.captured(3));
            out << (info.hasMatch() ? mark.captured(1) + openFence + info.captured(1) : line);
            continue;
        }

        // Commentaires, sur une ou plusieurs lignes.
        bool removed = false;
        for (qsizetype start = commentStart(line, 0); start >= 0; start = commentStart(line, start)) {
            qsizetype end = line.indexOf(QLatin1String("-->"), start + 4);
            qsizetype last = i;
            while (end < 0 && last < lastClose)
                end = lines.at(++last).indexOf(QLatin1String("-->"));
            if (end < 0)
                break;
            line = line.left(start) + (last == i ? line : lines.at(last)).mid(end + 3);
            i = last;
            removed = true;
        }
        if (removed && line.trimmed().isEmpty())
            line.clear();

        if (const QRegularExpressionMatch m = divOpen.match(line); m.hasMatch()) {
            ++depth;
            inList = false;
            out << QString() << DivOpen + divLabel(m.captured(1)) << QString();
            previousBlank = true;
            continue;
        }
        if (depth > 0 && divClose.match(line).hasMatch()) {
            --depth;
            inList = false;
            out << QString() << QString(DivClose) << QString();
            previousBlank = true;
            continue;
        }
        out << prepareLine(line);
        previousBlank = line.trimmed().isEmpty();
    }
    return out.join(QLatin1Char('\n'));
}

int MarkdownSource::imageWidth(const QString &fragment, int pageWidth)
{
    if (fragment.startsWith(QLatin1String("w=")))
        return std::clamp(fragment.mid(2).toInt(), 0, pageWidth);
    if (fragment.startsWith(QLatin1String("wp=")))
        return pageWidth * std::clamp(fragment.mid(3).toInt(), 0, 100) / 100;
    return 0;
}
