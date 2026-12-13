#include "editor/SnippetSession.h"

#include "editor/MultiCursor.h"
#include "editor/Snippet.h"

#include <Qsci/qsciscintilla.h>

#include <algorithm>

namespace {

using Sci = QsciScintillaBase;

long send(QsciScintilla *e, unsigned int msg, unsigned long w = 0, long l = 0)
{
    return e->SendScintilla(msg, w, l);
}

QString eolString(QsciScintilla *e)
{
    switch (send(e, Sci::SCI_GETEOLMODE)) {
    case Sci::SC_EOL_CRLF:
        return QStringLiteral("\r\n");
    case Sci::SC_EOL_CR:
        return QStringLiteral("\r");
    default:
        return QStringLiteral("\n");
    }
}

} // namespace

SnippetSession::SnippetSession(QsciScintilla *editor)
    : m_editor(editor)
{
}

int SnippetSession::currentIndex() const
{
    return m_active && m_pos >= 0 && m_pos < m_order.size() ? m_order.at(m_pos) : -1;
}

void SnippetSession::insert(const QString &body, long from, long to)
{
    end();

    // Indentation de la ligne (blancs du début, jusqu'à from) reprise à chaque saut de ligne.
    const long line = send(m_editor, Sci::SCI_LINEFROMPOSITION, static_cast<unsigned long>(from));
    const long lineStart = send(m_editor, Sci::SCI_POSITIONFROMLINE, static_cast<unsigned long>(line));
    const QString before = m_editor->text(static_cast<int>(lineStart), static_cast<int>(from));
    qsizetype blanks = 0;
    while (blanks < before.size() && (before.at(blanks) == QLatin1Char(' ') || before.at(blanks) == QLatin1Char('\t')))
        ++blanks;

    Snippet::Format format;
    format.newline = eolString(m_editor) + before.left(blanks);
    const int width = m_editor->indentationWidth() > 0 ? m_editor->indentationWidth() : m_editor->tabWidth();
    format.indentUnit = m_editor->indentationsUseTabs() ? QStringLiteral("\t") : QString(width, QLatin1Char(' '));
    const Snippet::Expansion expansion = Snippet::expand(body, format);

    const QByteArray bytes = expansion.text.toUtf8();
    m_editor->beginUndoAction();
    send(m_editor, Sci::SCI_SETTARGETRANGE, static_cast<unsigned long>(from), to);
    m_editor->SendScintilla(Sci::SCI_REPLACETARGET, static_cast<unsigned long>(bytes.size()), bytes.constData());
    m_editor->endUndoAction();

    // Champs : caractères → octets du document.
    auto bytePos = [&](int chars) { return from + expansion.text.left(chars).toUtf8().size(); };
    m_stops.clear();
    m_order.clear();
    for (const Snippet::Field &f : expansion.fields) {
        m_stops.append({f.index, bytePos(f.start), bytePos(f.start + f.length), false, f.parent});
        if (f.index > 0 && !m_order.contains(f.index))
            m_order.append(f.index);
    }
    std::sort(m_order.begin(), m_order.end());
    if (std::any_of(m_stops.cbegin(), m_stops.cend(), [](const Stop &s) { return s.index == 0; }))
        m_order.append(0);
    m_start = from;
    m_end = from + bytes.size();

    // Premier champ ; sans champ numéroté, $0 ou la fin du snippet termine aussitôt.
    m_active = true;
    select(0);
}

bool SnippetSession::isAlive(int index) const
{
    return std::any_of(m_stops.cbegin(), m_stops.cend(),
                       [index](const Stop &s) { return s.index == index && !s.dead; });
}

bool SnippetSession::isAncestor(int stop, int inner) const
{
    for (int p = m_stops.at(inner).parent; p >= 0; p = m_stops.at(p).parent) {
        if (p == stop)
            return true;
    }
    return false;
}

bool SnippetSession::select(int pos)
{
    while (pos < m_order.size() && !isAlive(m_order.at(pos)))
        ++pos;
    m_selecting = true;
    if (pos >= m_order.size()) {
        MultiCursor::setRanges(m_editor, {MultiCursor::Range{m_end, m_end}}, 0);
        m_selecting = false;
        end();
        return true;
    }
    m_pos = pos;
    const int index = m_order.at(pos);
    QList<MultiCursor::Range> ranges;
    for (const Stop &s : std::as_const(m_stops)) {
        if (s.index == index && !s.dead)
            ranges.append({s.start, s.end});
    }
    MultiCursor::setRanges(m_editor, ranges, 0);
    send(m_editor, Sci::SCI_SCROLLCARET);
    m_selecting = false;
    if (index == 0)
        end();   // $0 : position finale, comme Pulsar
    return true;
}

bool SnippetSession::nextField()
{
    if (!m_active)
        return false;
    return select(m_pos + 1);
}

bool SnippetSession::previousField()
{
    if (!m_active)
        return false;
    int pos = m_pos - 1;
    while (pos >= 0 && !isAlive(m_order.at(pos)))
        --pos;
    if (pos >= 0)
        select(pos);
    return true;
}

void SnippetSession::end()
{
    m_active = false;
    m_pos = -1;
    m_stops.clear();
    m_order.clear();
}

void SnippetSession::textInserted(long position, long length)
{
    if (!m_active)
        return;
    const int current = currentIndex();
    // Champs courants touchés par l'insertion (positions d'avant) : les champs qui les
    // contiennent grandissent avec eux, même à leur limite (« ${2:${1:type}_t} »).
    QList<int> touched;
    for (int i = 0; i < m_stops.size(); ++i) {
        const Stop &s = m_stops.at(i);
        if (s.index == current && !s.dead && s.start <= position && position <= s.end)
            touched.append(i);
    }
    auto containsTouched = [&](int i) {
        return std::any_of(touched.cbegin(), touched.cend(), [&](int t) { return isAncestor(i, t); });
    };

    if (position < m_start) {
        m_start += length;
        m_end += length;
    } else if (position <= m_end) {
        m_end += length;
    }
    for (int i = 0; i < m_stops.size(); ++i) {
        Stop &s = m_stops[i];
        if (position < s.start) {
            s.start += length;
            s.end += length;
        } else if (position > s.end) {
            continue;
        } else if (s.index == current || (position > s.start && position < s.end) || containsTouched(i)) {
            s.end += length;
        } else if (position == s.start) {
            s.start += length;   // insertion juste avant un autre champ
            s.end += length;
        }
    }
}

void SnippetSession::textDeleted(long position, long length)
{
    if (!m_active)
        return;
    const int current = currentIndex();
    const long delEnd = position + length;
    auto adjust = [&](long x) { return x <= position ? x : (x >= delEnd ? x - length : position); };
    for (Stop &s : m_stops) {
        // Un champ effacé en entier avec celui qui le contenait disparaît (Pulsar aussi).
        if (s.index != current
            && ((s.end > s.start && position <= s.start && s.end <= delEnd) || (s.start > position && s.end < delEnd)))
            s.dead = true;
        s.start = adjust(s.start);
        s.end = adjust(s.end);
    }
    m_start = adjust(m_start);
    m_end = adjust(m_end);
}

void SnippetSession::caretMoved()
{
    if (!m_active || m_selecting)
        return;
    const long caret = send(m_editor, Sci::SCI_GETCURRENTPOS);
    if (caret < m_start || caret > m_end)
        end();
}
