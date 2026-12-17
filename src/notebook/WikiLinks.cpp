#include "notebook/WikiLinks.h"

#include <QFileInfo>
#include <QRegularExpression>
#include <QUrl>

namespace {

using Line = std::function<void(QStringView line, qsizetype start)>;

// Fin de l'en-tête YAML (début de la ligne qui suit « --- ») ; 0 : pas d'en-tête.
qsizetype headerEnd(const QString &text)
{
    static const QRegularExpression header(QStringLiteral("\\A---[ \\t]*\\r?\\n(?:.*\\r?\\n)*?---[ \\t]*(?:\\r?\\n|\\z)"));
    return header.match(text).capturedLength();
}

// Morceaux de texte hors blocs ``` / ~~~ et hors `code`.
void forEachProse(const QString &text, const Line &use)
{
    static const QRegularExpression fence(QStringLiteral("^[ \\t>]*(?:(?:[-*+]|\\d{1,9}[.)])[ \\t]+)?(`{3,}|~{3,})([^\\r]*)"));
    QString open;   // marques du bloc ouvert
    for (qsizetype start = 0; start < text.size();) {
        qsizetype end = text.indexOf(QLatin1Char('\n'), start);
        if (end < 0)
            end = text.size();
        const QStringView line = QStringView(text).mid(start, end - start);
        const qsizetype lineStart = start;
        start = end + 1;
        if (line.contains(QLatin1String("```")) || line.contains(QLatin1String("~~~"))) {
            const auto mark = fence.matchView(line);
            if (mark.hasMatch()) {
                if (open.isEmpty())
                    open = mark.captured(1);
                else if (mark.captured(1).startsWith(open) && mark.capturedView(2).trimmed().isEmpty())
                    open.clear();
                continue;
            }
        }
        if (!open.isEmpty())
            continue;
        qsizetype pos = 0;
        while (pos < line.size()) {
            const qsizetype tick = line.indexOf(QLatin1Char('`'), pos);
            qsizetype after = tick;
            while (after >= 0 && after < line.size() && line.at(after) == QLatin1Char('`'))
                ++after;
            const qsizetype close = tick < 0 ? -1 : line.indexOf(line.mid(tick, after - tick), after);
            const qsizetype stop = close < 0 ? line.size() : tick;
            use(line.mid(pos, stop - pos), lineStart + pos);
            if (close < 0)
                break;
            pos = close + (after - tick);
        }
    }
}

void addUnique(QStringList *list, const QString &value)
{
    if (!value.isEmpty() && !list->contains(value))
        list->append(value);
}

QString unquoted(QString value)
{
    value = value.trimmed();
    if (value.size() >= 2 && value.front() == value.back()
        && (value.front() == QLatin1Char('"') || value.front() == QLatin1Char('\'')))
        return value.mid(1, value.size() - 2);
    return value;
}

// « clé: valeur », « clé: [a, b] », ou liste de « - a » dessous. Le reste du YAML est ignoré.
QList<std::pair<QString, QString>> readProperties(const QString &header)
{
    static const QRegularExpression entry(QStringLiteral("\\A([^\\s:#-][^:]{0,100}?)[ \\t]*:(?:[ \\t]+(.*))?\\z"));
    static const QRegularExpression item(QStringLiteral("\\A[ \\t]*-[ \\t]+(.+)\\z"));
    QList<std::pair<QString, QString>> properties;
    for (QString line : header.split(QLatin1Char('\n'))) {
        line = line.trimmed().isEmpty() ? QString() : line.remove(QLatin1Char('\r'));
        if (const auto m = item.match(line); m.hasMatch()) {
            if (!properties.isEmpty()) {
                QString &value = properties.last().second;
                value += (value.isEmpty() ? QString() : QStringLiteral(", ")) + unquoted(m.captured(1));
            }
        } else if (const auto m = entry.match(line); m.hasMatch()) {
            QString value = m.captured(2).trimmed();
            if (value.startsWith(QLatin1Char('[')) && value.endsWith(QLatin1Char(']'))
                && !value.startsWith(QLatin1String("[["))) {
                QStringList parts;
                for (const QString &part : value.mid(1, value.size() - 2).split(QLatin1Char(',')))
                    addUnique(&parts, unquoted(part));
                value = parts.join(QStringLiteral(", "));
            }
            properties << std::pair{m.captured(1), unquoted(value)};
        }
    }
    return properties;
}

QString escaped(const QString &text)
{
    static const QRegularExpression special(QStringLiteral("([\\\\`*_\\[\\]<>~])"));
    return QString(text).replace(special, QStringLiteral("\\\\1"));
}

} // namespace

QList<WikiLinks::Link> WikiLinks::parse(const QString &text)
{
    static const QRegularExpression link(
        QStringLiteral("(!?)\\[\\[([^\\[\\]|#\\r]{0,300})(?:#([^\\[\\]|\\r]{0,300}))?(?:\\|([^\\[\\]\\r]{0,300}))?\\]\\]"));
    QList<Link> links;
    if (!text.contains(QLatin1String("[[")))
        return links;
    forEachProse(text, [&links](QStringView line, qsizetype start) {
        if (!line.contains(QLatin1String("[[")))
            return;
        for (auto it = link.globalMatchView(line); it.hasNext();) {
            const auto m = it.next();
            Link l;
            l.start = start + m.capturedStart();
            l.length = m.capturedLength();
            l.embed = m.capturedLength(1) > 0;
            l.target = m.captured(2).trimmed();
            l.targetStart = start + m.capturedStart(2);
            l.targetLength = m.capturedLength(2);
            l.heading = m.captured(3).trimmed();
            l.label = m.captured(4).trimmed();
            if (!l.target.isEmpty() || !l.heading.isEmpty())
                links << l;
        }
    });
    return links;
}

WikiLinks::Content WikiLinks::read(const QString &text)
{
    Content content;
    for (const Link &link : parse(text))
        addUnique(&content.targets, link.target);
    const qsizetype body = headerEnd(text);
    if (body > 0)
        content.properties = readProperties(text.left(body));
    for (const auto &[key, value] : std::as_const(content.properties)) {
        if (key.compare(QLatin1String("tags"), Qt::CaseInsensitive) != 0)
            continue;
        for (QString tag : value.split(QLatin1Char(','))) {
            tag = tag.trimmed();
            addUnique(&content.tags, tag.startsWith(QLatin1Char('#')) ? tag.mid(1) : tag);
        }
    }
    // Une lettre au moins : « #12 » est un numéro.
    static const QRegularExpression tag(QStringLiteral("(?:^|[\\s(])#([\\w/-]*\\p{L}[\\w/-]*)"),
                                        QRegularExpression::UseUnicodePropertiesOption);
    forEachProse(text, [&content, body](QStringView line, qsizetype start) {
        if (start < body || !line.contains(QLatin1Char('#')))
            return;
        for (auto it = tag.globalMatchView(line); it.hasNext();)
            addUnique(&content.tags, it.next().captured(1));
    });
    return content;
}

QString WikiLinks::retarget(const QString &text, const QHash<QString, QString> &targets)
{
    QString out = text;
    const QList<Link> links = parse(text);
    for (auto it = links.crbegin(); it != links.crend(); ++it) {
        const auto found = targets.constFind(it->target);
        if (!it->target.isEmpty() && found != targets.cend())
            out.replace(it->targetStart, it->targetLength, *found);
    }
    return out;
}

QString WikiLinks::toMarkdown(const QString &text, const std::function<QString(const QString &)> &resolve)
{
    QString out = text;
    const QList<Link> links = parse(text);
    const qsizetype body = headerEnd(text);
    for (auto it = links.crbegin(); it != links.crend() && it->start >= body; ++it) {
        const QString path = it->target.isEmpty() ? QString() : resolve(it->target);
        const QString title = it->target + (it->heading.isEmpty() ? QString() : QStringLiteral(" › ") + it->heading);
        QString label = escaped(it->label.isEmpty() ? (it->target.isEmpty() ? it->heading : title) : it->label);
        QString url;
        if (it->target.isEmpty())
            url = QLatin1Char('#') + QString::fromLatin1(QUrl::toPercentEncoding(
                      it->heading.toLower().replace(QLatin1Char(' '), QLatin1Char('-'))));
        else   // absente : l'aperçu dira que le lien ne mène nulle part
            url = QLatin1Char('/') + QString::fromLatin1(QUrl::toPercentEncoding(path.isEmpty() ? it->target : path, "/"));
        const bool note = QFileInfo(path).suffix().compare(QLatin1String("md"), Qt::CaseInsensitive) == 0;
        const bool image = it->embed && !path.isEmpty() && !note;
        if (image) {   // ![[plan.excalidraw|300]] : largeur
            bool number = false;
            const int width = it->label.toInt(&number);
            if (number && width > 0) {
                url += QStringLiteral("#w=%1").arg(width);
                label = escaped(it->target);
            }
        }
        out.replace(it->start, it->length,
                    QString(image ? QStringLiteral("!") : QString()) + QLatin1Char('[') + label + QStringLiteral("](") + url
                        + QLatin1Char(')'));
    }
    return out;
}
