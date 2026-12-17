#include "editor/Autocomplete.h"

#include "editor/EditorTab.h"
#include "editor/MultiCursor.h"
#include "editor/SnippetSession.h"
#include "ui/FuzzyMatcher.h"

#include <QGuiApplication>
#include <QPainter>
#include <QPixmap>
#include <QScreen>
#include <QSet>

#include <algorithm>

namespace {

using Sci = QsciScintillaBase;

constexpr int SnippetImage = 1;
constexpr char TypeSeparator = '\x1e';   // pas « ? » : « condition ? vrai : faux » est un nom

bool isWordChar(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

// Petite pastille « { } » devant les snippets.
QPixmap snippetIcon(const QFont &font)
{
    const int size = std::max(12, QFontMetrics(font).height() - 2);
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x98, 0x76, 0xd8));
    p.drawRoundedRect(QRectF(0.5, 0.5, size - 1, size - 1), 3, 3);
    QFont f = font;
    f.setPixelSize(size * 2 / 3);
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 0, size, size), Qt::AlignCenter, QStringLiteral("{}"));
    return pm;
}

struct Scored
{
    Autocomplete::Candidate candidate;
    double score = 0;
};

void sortScored(QList<Scored> &list)
{
    std::stable_sort(list.begin(), list.end(), [](const Scored &a, const Scored &b) {
        if (a.score != b.score)
            return a.score > b.score;
        if (a.candidate.text.size() != b.candidate.text.size())
            return a.candidate.text.size() < b.candidate.text.size();
        return a.candidate.text < b.candidate.text;
    });
}

} // namespace

Autocomplete::Autocomplete(EditorTab *editor)
    : m_editor(editor)
{
}

QStringList Autocomplete::extractWords(const QString &text, int maxCount)
{
    QSet<QString> seen;
    QStringList words;
    const qsizetype n = std::min<qsizetype>(text.size(), MaxScannedChars);
    qsizetype i = 0;
    while (i < n && words.size() < maxCount) {
        if (!isWordChar(text.at(i))) {
            ++i;
            continue;
        }
        const qsizetype start = i;
        while (i < n && isWordChar(text.at(i)))
            ++i;
        // Un nombre n'est pas un mot à compléter.
        if (i - start >= MinWordLength && !text.at(start).isDigit()) {
            const QString w = text.mid(start, i - start);
            if (!seen.contains(w)) {
                seen.insert(w);
                words << w;
            }
        }
    }
    return words;
}

const QStringList &Autocomplete::words() const
{
    if (m_dirty) {
        // Début du document seulement : copier tout un gros fichier à chaque frappe se sentirait.
        const long size = std::min<long>(m_editor->SendScintilla(Sci::SCI_GETLENGTH), MaxScannedChars);
        m_words = extractWords(m_editor->readRange(0, size));
        m_dirty = false;
    }
    return m_words;
}

QString Autocomplete::prefixAtCaret() const
{
    // Fin de la ligne seulement : elle peut être énorme (fichier minifié).
    const long caret = m_editor->SendScintilla(Sci::SCI_GETCURRENTPOS);
    const long line = m_editor->SendScintilla(Sci::SCI_LINEFROMPOSITION, static_cast<unsigned long>(caret));
    const long lineStart = m_editor->SendScintilla(Sci::SCI_POSITIONFROMLINE, static_cast<unsigned long>(line));
    const bool cut = caret - lineStart > MaxPrefixBytes;
    const QString before = m_editor->readRange(cut ? caret - MaxPrefixBytes : lineStart, caret);
    qsizetype start = before.size();
    while (start > 0 && isWordChar(before.at(start - 1)))
        --start;
    if (cut && start <= 3)   // « mot » démesuré (base64…), peut-être coupé dans un caractère
        return {};
    return before.mid(start);
}

QList<Autocomplete::Candidate> Autocomplete::candidates(const QString &prefix) const
{
    const FuzzyMatcher matcher(prefix);
    // Première lettre imposée (sans casse) : « fo » ne propose pas « info ».
    auto firstMatches = [&prefix](const QString &text) {
        return prefix.isEmpty() || (!text.isEmpty() && text.front().toCaseFolded() == prefix.front().toCaseFolded());
    };

    QList<Scored> snippets;
    QSet<QString> snippetPrefixes;
    if (const SnippetLibrary *library = m_editor->snippetLibrary()) {
        for (const SnippetLibrary::Entry &e : library->snippets(m_editor->language())) {
            if (!firstMatches(e.prefix))
                continue;
            if (const auto score = matcher.score(e.prefix)) {
                snippets.append({{e.prefix, e.prefix + QStringLiteral(" — ") + e.name, true, e.body}, *score});
                snippetPrefixes.insert(e.prefix);
            }
        }
    }

    QList<Scored> words;
    QSet<QString> seen;
    QList<EditorTab *> editors = m_peers ? m_peers() : QList<EditorTab *>{};
    if (!editors.contains(m_editor))
        editors.prepend(m_editor);
    for (EditorTab *e : std::as_const(editors)) {
        for (const QString &w : e->autocomplete()->words()) {
            if (w == prefix || seen.contains(w) || snippetPrefixes.contains(w) || !firstMatches(w))
                continue;
            seen.insert(w);
            if (const auto score = matcher.score(w))
                words.append({{w, w, false, {}}, *score});
        }
    }

    sortScored(snippets);
    sortScored(words);
    QList<Candidate> result;
    for (const QList<Scored> *group : {&snippets, &words}) {
        for (const Scored &s : *group) {
            if (result.size() >= MaxItems)
                return result;
            result << s.candidate;
        }
    }
    return result;
}

bool Autocomplete::hasSingleSelection() const
{
    return m_editor->SendScintilla(Sci::SCI_GETSELECTIONS) == 1;
}

bool Autocomplete::isSnippetPrefix(const QString &prefix) const
{
    const SnippetLibrary *library = m_editor->snippetLibrary();
    if (!library)
        return false;
    const QList<SnippetLibrary::Entry> entries = library->snippets(m_editor->language());
    return std::any_of(entries.cbegin(), entries.cend(),
                       [&prefix](const SnippetLibrary::Entry &e) { return e.prefix == prefix; });
}

bool Autocomplete::caretOnScreen() const
{
    const long caret = m_editor->SendScintilla(Sci::SCI_GETCURRENTPOS);
    const QPoint point(int(m_editor->SendScintilla(Sci::SCI_POINTXFROMPOSITION, 0UL, caret)),
                       int(m_editor->SendScintilla(Sci::SCI_POINTYFROMPOSITION, 0UL, caret)));
    return QGuiApplication::screenAt(m_editor->viewport()->mapToGlobal(point)) != nullptr;
}

void Autocomplete::showList(const QList<Candidate> &list, long replaceFrom)
{
    // QScintilla plante si le curseur est hors de tout écran (fenêtre qui déborde).
    if (list.isEmpty() || !caretOnScreen()) {
        m_editor->cancelList();
        return;
    }
    if (!m_imageRegistered) {
        m_editor->registerImage(SnippetImage, snippetIcon(m_editor->font()));
        m_imageRegistered = true;
    }
    m_shown.clear();
    QStringList labels;
    for (const Candidate &c : list) {
        m_shown.insert(c.label, c);
        labels << (c.isSnippet ? c.label + QLatin1Char(TypeSeparator) + QString::number(SnippetImage) : c.label);
    }
    m_replaceFrom = replaceFrom;
    m_editor->SendScintilla(Sci::SCI_AUTOCSETTYPESEPARATOR, static_cast<unsigned long>(TypeSeparator));
    m_editor->SendScintilla(Sci::SCI_AUTOCSETORDER, static_cast<unsigned long>(Sci::SC_ORDER_CUSTOM));
    m_editor->SendScintilla(Sci::SCI_AUTOCSETIGNORECASE, 1UL);
    m_editor->SendScintilla(Sci::SCI_AUTOCSETMAXHEIGHT, 10UL);
    m_editor->showUserList(ListId, labels);
}

void Autocomplete::show(const QString &prefix, bool force)
{
    const bool tooShort = prefix.size() < m_editor->settings().autocompleteMinLength && !isSnippetPrefix(prefix);
    if (!hasSingleSelection() || prefix.isEmpty() || (!force && tooShort)) {
        m_editor->cancelList();
        return;
    }
    const long caret = m_editor->SendScintilla(Sci::SCI_GETCURRENTPOS);
    showList(candidates(prefix), caret - prefix.toUtf8().size());
}

bool Autocomplete::showExternal()
{
    if (!m_source || !hasSingleSelection())
        return false;
    int line = 0;
    int index = 0;
    m_editor->getCursorPosition(&line, &index);
    const QString text = m_editor->text(line);
    const auto answer = m_source(text.left(index), text.mid(index));
    if (!answer)
        return false;
    const long caret = m_editor->SendScintilla(Sci::SCI_GETCURRENTPOS);
    showList(answer->candidates, caret - answer->replaced.toUtf8().size());
    return true;
}

void Autocomplete::textTyped(const QString &text)
{
    const bool listOpen = m_editor->isListActive();
    if (text.isEmpty() || (!listOpen && !m_editor->settings().autocomplete))
        return;
    if (showExternal())
        return;
    if (!isWordChar(text.back())) {
        m_editor->cancelList();
        return;
    }
    show(prefixAtCaret(), listOpen);
}

void Autocomplete::textErased()
{
    if (!showExternal())
        show(prefixAtCaret(), true);
}

void Autocomplete::activate()
{
    if (!hasSingleSelection() || showExternal())
        return;
    const QString prefix = prefixAtCaret();
    const long caret = m_editor->SendScintilla(Sci::SCI_GETCURRENTPOS);
    showList(candidates(prefix), caret - prefix.toUtf8().size());
}

void Autocomplete::showSnippets()
{
    const SnippetLibrary *library = m_editor->snippetLibrary();
    if (!library || !hasSingleSelection())
        return;
    QList<Candidate> list;
    for (const SnippetLibrary::Entry &e : library->snippets(m_editor->language()))
        list << Candidate{e.prefix, e.prefix + QStringLiteral(" — ") + e.name, true, e.body};
    showList(list, m_editor->SendScintilla(Sci::SCI_GETCURRENTPOS));
}

void Autocomplete::choose(int id, const QString &label)
{
    const auto it = m_shown.constFind(label);
    if (id != ListId || it == m_shown.cend())
        return;
    const Candidate c = *it;
    const long caret = m_editor->SendScintilla(Sci::SCI_GETCURRENTPOS);
    const long from = m_replaceFrom >= 0 && m_replaceFrom <= caret ? m_replaceFrom : caret;
    if (c.isSnippet) {
        m_editor->snippetSession()->insert(c.body, from, caret);
        return;
    }
    const QByteArray bytes = c.text.toUtf8();
    m_editor->beginUndoAction();
    m_editor->SendScintilla(Sci::SCI_SETTARGETRANGE, static_cast<unsigned long>(from), caret);
    m_editor->SendScintilla(Sci::SCI_REPLACETARGET, static_cast<unsigned long>(bytes.size()), bytes.constData());
    m_editor->endUndoAction();
    const long end = from + bytes.size();
    MultiCursor::setRanges(m_editor, {MultiCursor::Range{end, end}}, 0);
}
