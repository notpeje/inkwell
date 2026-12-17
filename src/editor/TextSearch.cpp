#include "editor/TextSearch.h"

#include "editor/SearchPattern.h"

#include <Qsci/qsciscintilla.h>

#include <QByteArray>

#include <algorithm>

namespace {

using Sci = QsciScintillaBase;

long docLength(QsciScintilla *editor)
{
    return editor->SendScintilla(Sci::SCI_GETLENGTH);
}

// Passe par SearchPattern (PCRE), et non par Scintilla :
// - les regex : le std::regex de Scintilla est récursif (une ligne de 12 000 caractères fait
//   déborder la pile, donc planter) et sans limite de temps ;
// - un texte littéral avec des lettres accentuées, sans casse : Scintilla ne replie la casse
//   que pour l'ASCII.
bool usesPattern(const TextSearch::Options &o)
{
    return o.regex || (!o.caseSensitive && std::any_of(o.pattern.cbegin(), o.pattern.cend(), [](QChar c) {
        return c.unicode() > 127 && c.toLower() != c.toUpper();
    }));
}

// Lignes où l'expression a dû être abandonnée (trop coûteuse) avant d'arrêter la recherche :
// chacune prend du temps, et l'interface attend.
constexpr int MaxGivenUp = 20;

struct Found
{
    TextSearch::Match match;
    SearchPattern::Occurrence occurrence;
};

// Occurrences de la ligne line commençant à from (octets) ou après.
QList<Found> foundInLine(QsciScintilla *editor, const SearchPattern &pattern, long line, long from, int limit,
                         int *givenUp)
{
    const long start = editor->SendScintilla(Sci::SCI_POSITIONFROMLINE, static_cast<unsigned long>(line));
    const long end = editor->SendScintilla(Sci::SCI_GETLINEENDPOSITION, static_cast<unsigned long>(line));
    if (from > end)   // entre \r et \n
        return {};
    const QString text = editor->text(static_cast<int>(start), static_cast<int>(end));
    qsizetype unit = from > start ? editor->text(static_cast<int>(start), static_cast<int>(from)).size() : 0;
    long byte = std::max(from, start);
    bool gaveUp = false;
    QList<Found> found;
    // Unités UTF-16 → octets, en un seul passage.
    for (const SearchPattern::Occurrence &o : pattern.findAll(text, limit, unit, &gaveUp)) {
        byte += QStringView(text).mid(unit, o.start - unit).toUtf8().size();
        const long first = byte;
        byte += QStringView(text).mid(o.start, o.length).toUtf8().size();
        unit = o.start + o.length;
        found << Found{{first, byte}, o};
    }
    if (gaveUp)
        ++*givenUp;
    return found;
}

// Occurrences à partir de from, ligne par ligne (une occurrence ne passe pas à la ligne).
QList<Found> foundFrom(QsciScintilla *editor, const SearchPattern &pattern, long from, int limit)
{
    QList<Found> all;
    if (!pattern.isValid())
        return all;
    int givenUp = 0;
    const long lines = editor->SendScintilla(Sci::SCI_GETLINECOUNT);
    for (long line = editor->SendScintilla(Sci::SCI_LINEFROMPOSITION, static_cast<unsigned long>(from));
         line < lines && givenUp < MaxGivenUp && (limit < 0 || all.size() < limit); ++line)
        all << foundInLine(editor, pattern, line, from, limit < 0 ? -1 : limit - static_cast<int>(all.size()), &givenUp);
    return all;
}

// Dernière occurrence finissant à limit ou avant.
std::optional<TextSearch::Match> foundBefore(QsciScintilla *editor, const SearchPattern &pattern, long limit)
{
    if (!pattern.isValid())
        return std::nullopt;
    int givenUp = 0;
    for (long line = editor->SendScintilla(Sci::SCI_LINEFROMPOSITION, static_cast<unsigned long>(limit));
         line >= 0 && givenUp < MaxGivenUp; --line) {
        const QList<Found> found = foundInLine(editor, pattern, line, 0, -1, &givenUp);
        for (auto it = found.crbegin(); it != found.crend(); ++it) {
            if (it->match.end <= limit)
                return it->match;
        }
    }
    return std::nullopt;
}

// Occurrence qui occupe exactement m.
std::optional<SearchPattern::Occurrence> foundAt(QsciScintilla *editor, const SearchPattern &pattern,
                                                 const TextSearch::Match &m)
{
    if (!pattern.isValid())
        return std::nullopt;
    int givenUp = 0;
    const long line = editor->SendScintilla(Sci::SCI_LINEFROMPOSITION, static_cast<unsigned long>(m.start));
    const QList<Found> found = foundInLine(editor, pattern, line, m.start, 1, &givenUp);
    if (found.isEmpty() || found.constFirst().match != m)
        return std::nullopt;
    return found.constFirst().occurrence;
}

long replaceRange(QsciScintilla *editor, const TextSearch::Match &m, const QByteArray &text)
{
    editor->SendScintilla(Sci::SCI_SETTARGETRANGE, static_cast<unsigned long>(m.start), m.end);
    return m.start + editor->SendScintilla(Sci::SCI_REPLACETARGET, static_cast<uintptr_t>(text.size()), text.constData());
}

} // namespace

long TextSearch::searchIn(QsciScintilla *editor, const Options &options, long start, long end, long *matchEnd)
{
    const QByteArray text = options.pattern.toUtf8();
    const int flags = (options.caseSensitive ? Sci::SCFIND_MATCHCASE : 0) | (options.wholeWord ? Sci::SCFIND_WHOLEWORD : 0);
    editor->SendScintilla(Sci::SCI_SETSEARCHFLAGS, static_cast<unsigned long>(flags));
    editor->SendScintilla(Sci::SCI_SETTARGETRANGE, static_cast<unsigned long>(start), end);
    const long pos = editor->SendScintilla(Sci::SCI_SEARCHINTARGET, static_cast<uintptr_t>(text.size()),
                                           text.constData());
    if (pos >= 0 && matchEnd)
        *matchEnd = editor->SendScintilla(Sci::SCI_GETTARGETEND);
    return pos;
}

bool TextSearch::isValid(const Options &options, QString *error)
{
    const SearchPattern pattern(options);
    if (error)
        *error = pattern.errorString();
    return pattern.isValid();
}

std::optional<TextSearch::Match> TextSearch::find(QsciScintilla *editor, const Options &options, long from,
                                                  bool forward, bool wrap, bool *wrapped)
{
    if (wrapped)
        *wrapped = false;
    if (options.pattern.isEmpty())
        return std::nullopt;
    const long length = docLength(editor);
    const std::optional<SearchPattern> pattern = usesPattern(options) ? std::optional<SearchPattern>(options) : std::nullopt;
    const auto search = [&](long start) -> std::optional<Match> {
        if (pattern && !forward)
            return foundBefore(editor, *pattern, start);
        if (pattern) {
            const QList<Found> found = foundFrom(editor, *pattern, start, 1);
            return found.isEmpty() ? std::nullopt : std::optional(found.constFirst().match);
        }
        long end = 0;
        const long pos = searchIn(editor, options, start, forward ? length : 0, &end);
        return pos < 0 ? std::nullopt : std::optional(Match{pos, end});
    };
    auto match = search(std::clamp(from, 0L, length));
    if (!match && wrap) {
        match = search(forward ? 0 : length);
        if (match && wrapped)
            *wrapped = true;
    }
    return match;
}

QList<TextSearch::Match> TextSearch::findAll(QsciScintilla *editor, const Options &options, int limit)
{
    QList<Match> matches;
    if (options.pattern.isEmpty())
        return matches;
    if (usesPattern(options)) {
        for (const Found &found : foundFrom(editor, SearchPattern(options), 0, limit))
            matches << found.match;
        return matches;
    }
    const long length = docLength(editor);
    long pos = 0;
    while (limit < 0 || matches.size() < limit) {
        long end = 0;
        const long start = searchIn(editor, options, pos, length, &end);
        if (start < 0)
            break;
        matches << Match{start, end};
        pos = end;
    }
    return matches;
}

QString TextSearch::expand(const QString &replacement, const std::function<QString(int)> &group)
{
    QString out;
    out.reserve(replacement.size());
    for (qsizetype i = 0; i < replacement.size(); ++i) {
        const QChar c = replacement.at(i);
        const QChar next = i + 1 < replacement.size() ? replacement.at(i + 1) : QChar();
        if (c == QLatin1Char('$') && next == QLatin1Char('$')) {
            out += QLatin1Char('$');
            ++i;
        } else if (c == QLatin1Char('$') && next == QLatin1Char('&')) {
            out += group(0);
            ++i;
        } else if (c == QLatin1Char('$') && next >= QLatin1Char('0') && next <= QLatin1Char('9')) {
            out += group(next.digitValue());
            ++i;
        } else if (c == QLatin1Char('\\') && next == QLatin1Char('n')) {
            out += QLatin1Char('\n');
            ++i;
        } else if (c == QLatin1Char('\\') && next == QLatin1Char('t')) {
            out += QLatin1Char('\t');
            ++i;
        } else if (c == QLatin1Char('\\') && next == QLatin1Char('\\')) {
            out += QLatin1Char('\\');
            ++i;
        } else {
            out += c;
        }
    }
    return out;
}

QStringList TextSearch::captures(QsciScintilla *editor, const Options &options, const Match &m)
{
    if (options.regex) {
        if (const auto occurrence = foundAt(editor, SearchPattern(options), m))
            return occurrence->captures;
    }
    return {editor->text(static_cast<int>(m.start), static_cast<int>(m.end))};
}

long TextSearch::replace(QsciScintilla *editor, const Options &options, const Match &m, const QString &replacement)
{
    if (options.pattern.isEmpty())
        return -1;
    // Recherche refaite à l'endroit même : vérifie l'occurrence et donne les groupes.
    if (usesPattern(options)) {
        const SearchPattern pattern(options);
        const auto occurrence = foundAt(editor, pattern, m);
        return occurrence ? replaceRange(editor, m, pattern.replacementFor(*occurrence, replacement).toUtf8()) : -1;
    }
    long end = 0;
    if (searchIn(editor, options, m.start, docLength(editor), &end) != m.start || end != m.end)
        return -1;
    return replaceRange(editor, m, replacement.toUtf8());
}

int TextSearch::replaceAll(QsciScintilla *editor, const Options &options, const QString &replacement)
{
    struct Edit { Match match; QByteArray text; };
    QList<Edit> edits;
    if (usesPattern(options)) {
        const SearchPattern pattern(options);
        for (const Found &found : foundFrom(editor, pattern, 0, -1))
            edits << Edit{found.match, pattern.replacementFor(found.occurrence, replacement).toUtf8()};
    } else {
        for (const Match &m : findAll(editor, options))
            edits << Edit{m, replacement.toUtf8()};
    }
    if (edits.isEmpty())
        return 0;
    // De la fin vers le début : les positions restantes ne bougent pas.
    editor->SendScintilla(Sci::SCI_BEGINUNDOACTION);
    for (auto it = edits.crbegin(); it != edits.crend(); ++it)
        replaceRange(editor, it->match, it->text);
    editor->SendScintilla(Sci::SCI_ENDUNDOACTION);
    return static_cast<int>(edits.size());
}
