#include "editor/SearchPattern.h"

#include <QObject>

SearchPattern::SearchPattern(const TextSearch::Options &options)
    : m_options(options)
{
    QString pattern = options.regex ? options.pattern : QRegularExpression::escape(options.pattern);
    // Mot entier : pas de lettre, chiffre ou « _ » de part et d'autre (lettres accentuées
    // comprises, grâce aux propriétés Unicode).
    if (options.wholeWord)
        pattern = QStringLiteral("(?<!\\w)(?:") + pattern + QStringLiteral(")(?!\\w)");
    QRegularExpression::PatternOptions flags = QRegularExpression::UseUnicodePropertiesOption;
    if (!options.caseSensitive)
        flags |= QRegularExpression::CaseInsensitiveOption;
    // « ^ » et « $ » valent pour chaque ligne, comme dans l'éditeur ; (*ANYCRLF) : \r\n,
    // \r et \n sont des fins de ligne (« $ » tombe avant \r\n, pas entre les deux).
    flags |= QRegularExpression::MultilineOption;
    pattern.prepend(QStringLiteral("(*ANYCRLF)"));
    m_re = QRegularExpression(pattern, flags);
    m_re.optimize();
}

bool SearchPattern::isValid() const
{
    return !m_options.pattern.isEmpty() && m_re.isValid();
}

QString SearchPattern::errorString() const
{
    if (m_options.pattern.isEmpty())
        return {};
    return m_re.isValid() ? QString() : QObject::tr("Expression régulière invalide");
}

QList<SearchPattern::Occurrence> SearchPattern::findAll(const QString &text, int limit, qsizetype from, bool *gaveUp) const
{
    QList<Occurrence> list;
    if (!isValid())
        return list;
    // globalMatch avance d'elle-même après une occurrence vide.
    QRegularExpressionMatchIterator it = m_re.globalMatch(text, from);
    while (it.hasNext() && (limit < 0 || list.size() < limit)) {
        const QRegularExpressionMatch m = it.next();
        list << Occurrence{m.capturedStart(), m.capturedLength(), m.capturedTexts()};
    }
    if (gaveUp)
        *gaveUp = !it.isValid();
    return list;
}

QString SearchPattern::replacementFor(const Occurrence &o, const QString &replacement) const
{
    if (!m_options.regex)
        return replacement;
    return TextSearch::expand(replacement, [&o](int n) { return n < o.captures.size() ? o.captures.at(n) : QString(); });
}

QString SearchPattern::replaceAll(const QString &text, const QString &replacement, int *count) const
{
    const QList<Occurrence> occurrences = findAll(text);
    if (count)
        *count = static_cast<int>(occurrences.size());
    if (occurrences.isEmpty())
        return text;
    QString out;
    out.reserve(text.size());
    qsizetype pos = 0;
    for (const Occurrence &o : occurrences) {
        out += QStringView(text).mid(pos, o.start - pos);
        out += replacementFor(o, replacement);
        pos = o.start + o.length;
    }
    out += QStringView(text).mid(pos);
    return out;
}
