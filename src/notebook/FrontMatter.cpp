#include "notebook/FrontMatter.h"

#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace {

const QRegularExpression &entryPattern()
{
    static const QRegularExpression entry(QStringLiteral("\\A([^\\s:#-][^:]{0,100}?)[ \\t]*:(?:[ \\t]+(.*))?\\z"));
    return entry;
}

const QRegularExpression &itemPattern()
{
    static const QRegularExpression item(QStringLiteral("\\A([ \\t]*-[ \\t]+)(.+)\\z"));
    return item;
}

bool isQuoted(const QString &value)
{
    return value.size() >= 2 && value.front() == value.back()
           && (value.front() == QLatin1Char('"') || value.front() == QLatin1Char('\''));
}

QString unquoted(const QString &text)
{
    QString value = text.trimmed();
    if (!isQuoted(value))
        return value;
    const bool simple = value.front() == QLatin1Char('\'');
    value = value.mid(1, value.size() - 2);
    if (simple)
        return value.replace(QLatin1String("''"), QLatin1String("'"));
    static const QRegularExpression escape(QStringLiteral("\\\\([\\\\\"])"));
    return value.replace(escape, QStringLiteral("\\1"));
}

bool isInlineList(const QString &raw)
{
    return raw.startsWith(QLatin1Char('[')) && raw.endsWith(QLatin1Char(']')) && !raw.startsWith(QLatin1String("[["));
}

QStringList parts(const QString &list)
{
    QStringList result;
    for (const QString &part : list.split(QLatin1Char(',')))
        if (const QString text = unquoted(part); !text.isEmpty() && !result.contains(text))
            result << text;
    return result;
}

// Valeur telle qu'elle s'écrit en YAML : entre guillemets si elle serait mal comprise sans.
QString encoded(const QString &value, bool quote, bool inList)
{
    static const QRegularExpression risky(QStringLiteral("\\A[-?:,\\[\\]{}#&*!|>'\"%@`+=]|: |:\\z| #|\\A0\\d"));
    static const QRegularExpression inside(QStringLiteral("[\\[\\]{}]"));
    if (!quote && !risky.match(value).hasMatch() && !(inList && value.contains(inside)))
        return value;
    QString text = value;
    text.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('"'), QLatin1String("\\\""));
    return QLatin1Char('"') + text + QLatin1Char('"');
}

// Valeur qu'une réécriture pourrait abîmer.
bool isComplex(const QString &raw)
{
    if (raw.isEmpty())
        return false;
    if (isQuoted(raw))
        return raw.mid(1, raw.size() - 2).remove(QLatin1String("\\\"")).remove(QLatin1String("''")).contains(raw.front());
    if (QStringLiteral("|>{&*!\"'").contains(raw.front()) || raw.contains(QLatin1String(" #")) || raw.startsWith(QLatin1Char('#')))
        return true;
    if (raw.startsWith(QLatin1Char('[')) && !raw.startsWith(QLatin1String("[["))) {
        if (!isInlineList(raw))
            return true;
        // Une virgule entre guillemets couperait un élément en deux.
        const QStringList items = raw.mid(1, raw.size() - 2).split(QLatin1Char(','));
        return std::any_of(items.cbegin(), items.cend(), [](const QString &item) {
            const QString t = item.trimmed();
            return !isQuoted(t) && (t.contains(QLatin1Char('"')) || t.startsWith(QLatin1Char('\'')) || t.contains(QLatin1Char('[')));
        });
    }
    return false;
}

} // namespace

qsizetype FrontMatter::end(const QString &text)
{
    static const QRegularExpression header(QStringLiteral("\\A---[ \\t]*\\r?\\n(?:.*\\r?\\n)*?---[ \\t]*(?:\\r?\\n|\\z)"));
    return text.startsWith(QLatin1String("---")) ? header.match(text).capturedLength() : 0;
}

FrontMatter::Properties FrontMatter::read(const QString &text)
{
    Properties properties;
    const QString header = text.left(end(text));
    for (QString line : header.split(QLatin1Char('\n'))) {
        line.remove(QLatin1Char('\r'));
        if (const auto m = itemPattern().match(line); m.hasMatch()) {
            if (!properties.isEmpty()) {
                QString &value = properties.last().second;
                value += (value.isEmpty() ? QString() : QStringLiteral(", ")) + unquoted(m.captured(2));
            }
        } else if (const auto m = entryPattern().match(line); m.hasMatch()) {
            const QString raw = m.captured(2).trimmed();
            properties << std::pair{m.captured(1), isInlineList(raw) ? parts(raw.mid(1, raw.size() - 2)).join(QStringLiteral(", "))
                                                                     : unquoted(raw)};
        }
    }
    return properties;
}

QString FrontMatter::value(const Properties &properties, const QString &key)
{
    const auto it = std::find_if(properties.cbegin(), properties.cend(), [&key](const auto &p) {
        return p.first.compare(key, Qt::CaseInsensitive) == 0;
    });
    return it == properties.cend() ? QString() : it->second;
}

std::optional<QString> FrontMatter::set(const QString &text, const QString &key, const QString &newValue)
{
    const QString value = newValue.simplified();
    const qsizetype headerSize = end(text);
    if (!entryPattern().match(key + QLatin1Char(':')).hasMatch())
        return {};
    const bool crlf = text.left(text.indexOf(QLatin1Char('\n')) + 1).endsWith(QLatin1String("\r\n"));
    const QString eol = crlf ? QStringLiteral("\r\n") : QStringLiteral("\n");
    const bool isTags = key.compare(QLatin1String("tags"), Qt::CaseInsensitive) == 0;
    const auto inlineList = [](const QStringList &items) {
        QStringList out;
        for (const QString &item : items)
            out << encoded(item, false, true);
        return out.isEmpty() ? QString() : QLatin1Char('[') + out.join(QStringLiteral(", ")) + QLatin1Char(']');
    };
    const auto line = [](const QString &name, const QString &coded) {
        return name + QLatin1Char(':') + (coded.isEmpty() ? QString() : QLatin1Char(' ') + coded);
    };
    const QString fresh = line(key, isTags ? inlineList(parts(value)) : encoded(value, false, false));
    if (headerSize == 0) {
        if (text.startsWith(QLatin1String("---")))   // en-tête jamais fermé, ou simple filet
            return {};
        return QStringLiteral("---") + eol + fresh + eol + QStringLiteral("---") + eol + eol + text;
    }

    QStringList lines = text.left(headerSize).split(QLatin1Char('\n'));   // avec leurs \r
    const auto bare = [&lines](qsizetype i) {
        QString l = lines.at(i);
        return l.endsWith(QLatin1Char('\r')) ? l.chopped(1) : l;
    };
    qsizetype last = lines.size() - 1;   // ligne « --- » de fin
    while (last > 0 && bare(last).trimmed() != QLatin1String("---"))
        --last;
    qsizetype at = -1;
    for (qsizetype i = 1; i < last && at < 0; ++i)
        if (const auto m = entryPattern().match(bare(i)); m.hasMatch() && m.captured(1).compare(key, Qt::CaseInsensitive) == 0)
            at = i;
    const QString cr = crlf ? QStringLiteral("\r") : QString();
    const auto entryAt = at < 0 ? QRegularExpressionMatch() : entryPattern().match(bare(at));
    if (at < 0) {
        lines.insert(last, fresh + cr);
    } else {
        const QString raw = entryAt.captured(2).trimmed();
        qsizetype next = at + 1;   // suite de la valeur
        QString indent;
        while (next < last && !entryPattern().match(bare(next)).hasMatch()) {
            const auto item = itemPattern().match(bare(next));
            if (!item.hasMatch()) {
                if (!bare(next).trimmed().isEmpty() && !bare(next).startsWith(QLatin1Char('#')))
                    return {};   // texte sur plusieurs lignes, objet
                break;
            }
            if (isComplex(item.captured(2).trimmed()) || !raw.isEmpty())
                return {};
            if (indent.isEmpty())
                indent = item.captured(1);
            ++next;
        }
        if (isComplex(raw))
            return {};
        const QString name = entryAt.captured(1);
        QStringList replacement;
        if (!indent.isEmpty()) {
            replacement << line(name, {}) + cr;
            for (const QString &item : parts(value))
                replacement << indent + encoded(item, false, false) + cr;
        } else if (isInlineList(raw) || isTags) {
            replacement << line(name, inlineList(parts(value))) + cr;
        } else {
            replacement << line(name, value.isEmpty() ? QString() : encoded(value, isQuoted(raw), false)) + cr;
        }
        lines.remove(at, next - at);
        for (qsizetype i = 0; i < replacement.size(); ++i)
            lines.insert(at + i, replacement.at(i));
    }
    const QString result = lines.join(QLatin1Char('\n')) + text.mid(headerSize);

    // Dernière sécurité : ne rendre que ce qui se relit avec la bonne valeur, le reste inchangé.
    Properties before = read(text), after = read(result);
    const auto isKey = [&key](const auto &p) { return p.first.compare(key, Qt::CaseInsensitive) == 0; };
    const QString read = FrontMatter::value(after, key);
    if (read != value && read != parts(value).join(QStringLiteral(", ")))
        return {};
    before.removeIf(isKey);
    after.removeIf(isKey);
    return before == after ? std::optional(result) : std::nullopt;
}
