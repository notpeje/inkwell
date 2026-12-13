#include "editor/TextSearch.h"

#include <Qsci/qsciscintilla.h>

#include <QByteArray>
#include <QObject>

#include <algorithm>

namespace {

using Sci = QsciScintillaBase;

long docLength(QsciScintilla *editor)
{
    return editor->SendScintilla(Sci::SCI_GETLENGTH);
}

// Scintilla ne replie la casse que pour l'ASCII (QScintilla ne lui donne pas de table
// Unicode) : un texte littéral avec des lettres accentuées, sans casse, devient une regex
// où chaque lettre est une classe des deux casses (« été » → « [éÉ]t[éÉ] »).
TextSearch::Options effective(const TextSearch::Options &o)
{
    if (o.regex || o.caseSensitive)
        return o;
    const bool foreign = std::any_of(o.pattern.cbegin(), o.pattern.cend(), [](QChar c) {
        return c.unicode() > 127 && c.toLower() != c.toUpper();
    });
    if (!foreign)
        return o;
    static const QString special = QStringLiteral("\\^$.|?*+()[]{}/-");
    QString re;
    for (const QChar c : o.pattern) {
        if (c.toLower() != c.toUpper())
            re += QLatin1Char('[') + c.toLower() + c.toUpper() + QLatin1Char(']');
        else if (special.contains(c))
            re += QLatin1Char('\\') + c;
        else
            re += c;
    }
    return TextSearch::Options{re, false, o.wholeWord, true};
}

int searchFlags(const TextSearch::Options &o)
{
    int flags = 0;
    if (o.caseSensitive)
        flags |= Sci::SCFIND_MATCHCASE;
    if (o.regex)
        flags |= Sci::SCFIND_REGEXP | Sci::SCFIND_CXX11REGEX;
    else if (o.wholeWord)
        flags |= Sci::SCFIND_WHOLEWORD;   // ignoré par Scintilla en mode regex
    return flags;
}

QByteArray searchText(const TextSearch::Options &o)
{
    // En regex, le mot entier s'écrit dans le motif.
    if (o.regex && o.wholeWord)
        return (QStringLiteral("\\b(?:") + o.pattern + QStringLiteral(")\\b")).toUtf8();
    return o.pattern.toUtf8();
}

// Groupe n de la dernière recherche regex (vide s'il n'a rien capturé) ; 0 : tout le
// texte trouvé, lu dans la cible (SCI_GETTAG ne donne pas le groupe 0).
QString tag(QsciScintilla *editor, int n)
{
    if (n == 0) {
        const long len = editor->SendScintilla(Sci::SCI_GETTARGETTEXT, 0UL, static_cast<void *>(nullptr));
        QByteArray buffer(len + 1, '\0');
        editor->SendScintilla(Sci::SCI_GETTARGETTEXT, 0UL, static_cast<void *>(buffer.data()));
        buffer.truncate(len);
        return QString::fromUtf8(buffer);
    }
    const long len = editor->SendScintilla(Sci::SCI_GETTAG, static_cast<unsigned long>(n),
                                           static_cast<void *>(nullptr));
    if (len <= 0)
        return {};
    QByteArray buffer(len + 1, '\0');
    editor->SendScintilla(Sci::SCI_GETTAG, static_cast<unsigned long>(n), static_cast<void *>(buffer.data()));
    buffer.truncate(len);
    return QString::fromUtf8(buffer);
}

} // namespace

long TextSearch::searchIn(QsciScintilla *editor, const Options &requested, long start, long end, long *matchEnd)
{
    const Options options = effective(requested);
    const QByteArray text = searchText(options);
    editor->SendScintilla(Sci::SCI_SETSTATUS, Sci::SC_STATUS_OK);
    editor->SendScintilla(Sci::SCI_SETSEARCHFLAGS, static_cast<unsigned long>(searchFlags(options)));
    editor->SendScintilla(Sci::SCI_SETTARGETRANGE, static_cast<unsigned long>(start), static_cast<long>(end));
    const long pos = editor->SendScintilla(Sci::SCI_SEARCHINTARGET, static_cast<uintptr_t>(text.size()),
                                           text.constData());
    // Une regex invalide donne -2, ou -1 avec un état d'avertissement selon la version.
    if (pos == -2 || editor->SendScintilla(Sci::SCI_GETSTATUS) == Sci::SC_STATUS_WARNREGEX) {
        editor->SendScintilla(Sci::SCI_SETSTATUS, Sci::SC_STATUS_OK);
        return -2;
    }
    if (pos >= 0 && matchEnd)
        *matchEnd = editor->SendScintilla(Sci::SCI_GETTARGETEND);
    return pos;
}

long TextSearch::searchBackward(QsciScintilla *editor, const Options &options, long limit, long *matchEnd)
{
    // Texte littéral : la recherche arrière de Scintilla convient.
    if (!options.regex)
        return searchIn(editor, options, limit, 0, matchEnd);
    // Regex : Scintilla n'y trouve jamais d'occurrence vide (« ^ », « $ »). On remonte
    // ligne par ligne, et dans chaque ligne on garde la dernière occurrence vers l'avant.
    for (long line = editor->SendScintilla(Sci::SCI_LINEFROMPOSITION, static_cast<unsigned long>(limit));
         line >= 0; --line) {
        long pos = editor->SendScintilla(Sci::SCI_POSITIONFROMLINE, static_cast<unsigned long>(line));
        long lastStart = -1;
        long lastEnd = 0;
        while (pos <= limit) {
            long end = 0;
            const long start = searchIn(editor, options, pos, limit, &end);
            if (start == -2)
                return -2;
            if (start < 0 || end > limit)
                break;
            lastStart = start;
            lastEnd = end;
            if (end > start)
                pos = end;
            else if (start >= limit)
                break;
            else
                pos = editor->SendScintilla(Sci::SCI_POSITIONAFTER, static_cast<unsigned long>(start));
        }
        if (lastStart >= 0) {
            if (matchEnd)
                *matchEnd = lastEnd;
            return lastStart;
        }
    }
    return -1;
}

bool TextSearch::isValid(QsciScintilla *editor, const Options &options, QString *error)
{
    if (options.pattern.isEmpty()) {
        if (error)
            *error = QString();
        return false;
    }
    if (options.regex && searchIn(editor, options, 0, docLength(editor), nullptr) == -2) {
        if (error)
            *error = QObject::tr("Expression régulière invalide");
        return false;
    }
    if (error)
        error->clear();
    return true;
}

std::optional<TextSearch::Match> TextSearch::find(QsciScintilla *editor, const Options &options, long from,
                                                  bool forward, bool wrap, bool *wrapped)
{
    if (wrapped)
        *wrapped = false;
    if (options.pattern.isEmpty())
        return std::nullopt;
    const long length = docLength(editor);
    from = std::clamp(from, 0L, length);
    long end = 0;
    long pos = forward ? searchIn(editor, options, from, length, &end) : searchBackward(editor, options, from, &end);
    if (pos == -2)
        return std::nullopt;
    if (pos < 0 && wrap) {
        pos = forward ? searchIn(editor, options, 0, length, &end) : searchBackward(editor, options, length, &end);
        if (pos >= 0 && wrapped)
            *wrapped = true;
    }
    if (pos < 0)
        return std::nullopt;
    return Match{pos, end};
}

QList<TextSearch::Match> TextSearch::findAll(QsciScintilla *editor, const Options &options, int limit)
{
    QList<Match> matches;
    if (options.pattern.isEmpty())
        return matches;
    const long length = docLength(editor);
    long pos = 0;
    while (pos <= length && (limit < 0 || matches.size() < limit)) {
        long end = 0;
        const long start = searchIn(editor, options, pos, length, &end);
        if (start < 0)
            break;
        matches << Match{start, end};
        if (end > start)
            pos = end;
        else if (start >= length)
            break;
        else   // occurrence vide (« ^ », « x* ») : un caractère plus loin
            pos = editor->SendScintilla(Sci::SCI_POSITIONAFTER, static_cast<unsigned long>(start));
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

QString TextSearch::expandReplacement(QsciScintilla *editor, const Options &options, const QString &replacement)
{
    if (!options.regex)
        return replacement;
    return expand(replacement, [editor](int n) { return tag(editor, n); });
}

QStringList TextSearch::captures(QsciScintilla *editor, const Options &options, const Match &m)
{
    const QString whole = editor->text(static_cast<int>(m.start), static_cast<int>(m.end));
    if (!options.regex)
        return {whole};
    long end = 0;
    if (searchIn(editor, options, m.start, docLength(editor), &end) != m.start || end != m.end)
        return {whole};
    QStringList groups{whole};
    for (int n = 1; n <= 9; ++n)
        groups << tag(editor, n);
    return groups;
}

long TextSearch::replace(QsciScintilla *editor, const Options &options, const Match &m, const QString &replacement)
{
    // Recherche refaite à l'endroit même : vérifie l'occurrence et remplit les groupes.
    long end = 0;
    if (searchIn(editor, options, m.start, docLength(editor), &end) != m.start || end != m.end)
        return -1;
    const QByteArray text = expandReplacement(editor, options, replacement).toUtf8();
    editor->SendScintilla(Sci::SCI_SETTARGETRANGE, static_cast<unsigned long>(m.start), static_cast<long>(m.end));
    const long len = editor->SendScintilla(Sci::SCI_REPLACETARGET, static_cast<uintptr_t>(text.size()),
                                           text.constData());
    return m.start + len;
}

int TextSearch::replaceAll(QsciScintilla *editor, const Options &options, const QString &replacement)
{
    if (!isValid(editor, options))
        return 0;
    int count = 0;
    long pos = 0;
    editor->SendScintilla(Sci::SCI_BEGINUNDOACTION);
    while (true) {
        const long length = docLength(editor);
        if (pos > length)
            break;
        long end = 0;
        const long start = searchIn(editor, options, pos, length, &end);
        if (start < 0)
            break;
        const QByteArray text = expandReplacement(editor, options, replacement).toUtf8();
        editor->SendScintilla(Sci::SCI_SETTARGETRANGE, static_cast<unsigned long>(start), static_cast<long>(end));
        const long len = editor->SendScintilla(Sci::SCI_REPLACETARGET, static_cast<uintptr_t>(text.size()),
                                               text.constData());
        ++count;
        pos = start + len;
        if (end == start) {   // occurrence vide : un caractère plus loin, sinon on boucle
            if (pos >= docLength(editor))
                break;
            pos = editor->SendScintilla(Sci::SCI_POSITIONAFTER, static_cast<unsigned long>(pos));
        }
    }
    editor->SendScintilla(Sci::SCI_ENDUNDOACTION);
    return count;
}
