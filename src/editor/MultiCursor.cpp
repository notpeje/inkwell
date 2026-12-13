#include "editor/MultiCursor.h"

#include <Qsci/qsciscintilla.h>

#include <QApplication>
#include <QClipboard>

#include <algorithm>

namespace {

using Sci = QsciScintillaBase;

long send(const QsciScintilla *e, unsigned int msg, unsigned long w = 0, long l = 0)
{
    return e->SendScintilla(msg, w, l);
}

QList<MultiCursor::Range> sortedByPosition(QList<MultiCursor::Range> list)
{
    std::sort(list.begin(), list.end(),
              [](const MultiCursor::Range &a, const MultiCursor::Range &b) { return a.start() < b.start(); });
    return list;
}

} // namespace

MultiCursor::MultiCursor(QsciScintilla *editor)
    : m_editor(editor)
{
}

void MultiCursor::enable(QsciScintilla *editor)
{
    send(editor, Sci::SCI_SETMULTIPLESELECTION, 1);          // ctrl-clic ajoute un curseur
    send(editor, Sci::SCI_SETADDITIONALSELECTIONTYPING, 1);  // saisie sur toutes les sélections
    send(editor, Sci::SCI_SETMULTIPASTE, Sci::SC_MULTIPASTE_EACH);
}

QList<MultiCursor::Range> MultiCursor::ranges(const QsciScintilla *editor)
{
    QList<Range> list;
    const long n = send(editor, Sci::SCI_GETSELECTIONS);
    for (long i = 0; i < n; ++i)
        list << Range{send(editor, Sci::SCI_GETSELECTIONNANCHOR, i), send(editor, Sci::SCI_GETSELECTIONNCARET, i)};
    return list;
}

int MultiCursor::mainIndex(const QsciScintilla *editor)
{
    return static_cast<int>(send(editor, Sci::SCI_GETMAINSELECTION));
}

void MultiCursor::setRanges(QsciScintilla *editor, const QList<Range> &ranges, int main)
{
    if (ranges.isEmpty())
        return;
    send(editor, Sci::SCI_SETSELECTION, ranges.first().caret, ranges.first().anchor);   // efface les autres
    for (qsizetype i = 1; i < ranges.size(); ++i)
        send(editor, Sci::SCI_ADDSELECTION, ranges.at(i).caret, ranges.at(i).anchor);
    send(editor, Sci::SCI_SETMAINSELECTION, std::clamp(main, 0, static_cast<int>(ranges.size()) - 1));
}

bool MultiCursor::prepareSearch()
{
    // Partir d'un simple curseur : le mot sous le curseur, puis ses occurrences en mot entier
    // (comme Pulsar) ; partir d'une sélection : n'importe quelle occurrence du texte.
    const QList<Range> list = ranges(m_editor);
    const bool empty = list.at(mainIndex(m_editor)).isEmpty();
    if (list.size() == 1) {
        m_wholeWord = empty || list.first() == m_expanded;
        m_added.clear();
    }
    send(m_editor, Sci::SCI_TARGETWHOLEDOCUMENT);
    send(m_editor, Sci::SCI_SETSEARCHFLAGS, Sci::SCFIND_MATCHCASE | (m_wholeWord ? Sci::SCFIND_WHOLEWORD : 0));
    return empty;
}

void MultiCursor::rememberExpanded(bool wasEmpty)
{
    if (wasEmpty)
        m_expanded = ranges(m_editor).at(mainIndex(m_editor));
}

void MultiCursor::pushAdded(int countBefore)
{
    const QList<Range> list = ranges(m_editor);
    for (qsizetype i = countBefore; i < list.size(); ++i)
        m_added << list.at(i);
}

void MultiCursor::selectNext()
{
    const bool wasEmpty = prepareSearch();
    const int before = static_cast<int>(ranges(m_editor).size());
    send(m_editor, Sci::SCI_MULTIPLESELECTADDNEXT);   // sans sélection : sélectionne le mot
    rememberExpanded(wasEmpty);
    if (ranges(m_editor).size() > before)
        pushAdded(before);
    m_editor->ensureCursorVisible();
}

void MultiCursor::selectAll()
{
    const bool wasEmpty = prepareSearch();
    if (wasEmpty) {
        send(m_editor, Sci::SCI_MULTIPLESELECTADDEACH);   // d'abord le mot sous le curseur
        rememberExpanded(true);
    }
    const int before = static_cast<int>(ranges(m_editor).size());
    send(m_editor, Sci::SCI_MULTIPLESELECTADDEACH);
    pushAdded(before);
}

void MultiCursor::skipNext()
{
    const QList<Range> list = ranges(m_editor);
    const int main = mainIndex(m_editor);
    if (list.at(main).isEmpty()) {   // rien à passer : simple ctrl-d
        selectNext();
        return;
    }
    const Range skipped = list.at(main);
    prepareSearch();
    send(m_editor, Sci::SCI_MULTIPLESELECTADDNEXT);
    const QList<Range> after = ranges(m_editor);
    if (after.size() == list.size())
        return;   // pas d'autre occurrence : on garde la sélection
    const Range added = after.last();
    m_added.removeAll(skipped);
    m_added << added;
    send(m_editor, Sci::SCI_DROPSELECTIONN, static_cast<unsigned long>(after.indexOf(skipped)));
    send(m_editor, Sci::SCI_SETMAINSELECTION, static_cast<unsigned long>(ranges(m_editor).indexOf(added)));
    m_editor->ensureCursorVisible();
}

void MultiCursor::undoSelection()
{
    while (!m_added.isEmpty()) {
        const Range last = m_added.takeLast();
        const QList<Range> list = ranges(m_editor);
        const qsizetype index = list.indexOf(last);
        if (index < 0)
            continue;   // déjà retirée ou modifiée depuis : on remonte la pile
        if (list.size() < 2)
            break;
        send(m_editor, Sci::SCI_DROPSELECTIONN, static_cast<unsigned long>(index));
        // La principale redevient la dernière ajoutée encore présente, sinon la dernière.
        const QList<Range> now = ranges(m_editor);
        qsizetype main = now.size() - 1;
        for (qsizetype i = m_added.size() - 1; i >= 0; --i) {
            if (now.contains(m_added.at(i))) {
                main = now.indexOf(m_added.at(i));
                break;
            }
        }
        send(m_editor, Sci::SCI_SETMAINSELECTION, static_cast<unsigned long>(main));
        m_editor->ensureCursorVisible();
        return;
    }
    m_added.clear();
}

void MultiCursor::addVertical(int direction)
{
    const QList<Range> list = ranges(m_editor);
    // Sélection la plus haute (vers le haut) ou la plus basse (vers le bas).
    auto lineOf = [this](long pos) { return send(m_editor, Sci::SCI_LINEFROMPOSITION, pos); };
    const Range from = *std::min_element(list.begin(), list.end(), [&](const Range &a, const Range &b) {
        return direction < 0 ? lineOf(a.caret) < lineOf(b.caret) : lineOf(a.caret) > lineOf(b.caret);
    });
    const long caretLine = lineOf(from.caret);
    const long anchorLine = lineOf(from.anchor);
    const long caretCol = send(m_editor, Sci::SCI_GETCOLUMN, from.caret);
    // Sélection sur plusieurs lignes : seul le curseur est reporté.
    const long anchorCol = anchorLine == caretLine ? send(m_editor, Sci::SCI_GETCOLUMN, from.anchor) : caretCol;
    const long need = std::max(caretCol, anchorCol);
    const long lineCount = send(m_editor, Sci::SCI_GETLINECOUNT);

    for (long line = caretLine + direction; line >= 0 && line < lineCount; line += direction) {
        const long endCol = send(m_editor, Sci::SCI_GETCOLUMN, send(m_editor, Sci::SCI_GETLINEENDPOSITION, line));
        if (endCol < need)
            continue;   // ligne trop courte
        const Range added{send(m_editor, Sci::SCI_FINDCOLUMN, line, anchorCol),
                          send(m_editor, Sci::SCI_FINDCOLUMN, line, caretCol)};
        if (list.contains(added))
            return;
        send(m_editor, Sci::SCI_ADDSELECTION, added.caret, added.anchor);
        m_added << added;
        m_editor->ensureCursorVisible();
        return;
    }
}

void MultiCursor::consolidate()
{
    const QList<Range> list = ranges(m_editor);
    send(m_editor, Sci::SCI_CANCEL);   // ferme aussi complétion et bulles d'aide
    if (list.size() > 1)
        setRanges(m_editor, {list.first()}, 0);
    m_added.clear();
}

void MultiCursor::toggleCaretAt(long position)
{
    const QList<Range> list = ranges(m_editor);
    const Range caret{position, position};
    const qsizetype index = list.indexOf(caret);
    if (index >= 0) {
        if (list.size() > 1)
            send(m_editor, Sci::SCI_DROPSELECTIONN, static_cast<unsigned long>(index));
        return;
    }
    send(m_editor, Sci::SCI_ADDSELECTION, position, position);
    m_added << caret;
}

void MultiCursor::copy()
{
    const QList<Range> list = sortedByPosition(ranges(m_editor));
    const bool allEmpty = std::all_of(list.begin(), list.end(), [](const Range &r) { return r.isEmpty(); });
    if (list.size() < 2 || allEmpty) {
        m_editor->copy();
        return;
    }
    QStringList texts;
    for (const Range &r : list)
        texts << m_editor->text(static_cast<int>(r.start()), static_cast<int>(r.end()));
    QApplication::clipboard()->setText(texts.join(QLatin1Char('\n')));
}

void MultiCursor::cut()
{
    const QList<Range> list = sortedByPosition(ranges(m_editor));
    if (list.size() < 2) {
        m_editor->cut();
        return;
    }
    copy();
    replaceEach(list, QStringList(list.size(), QString()));
}

void MultiCursor::paste()
{
    const QList<Range> list = sortedByPosition(ranges(m_editor));
    QString text = QApplication::clipboard()->text();
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    QStringList pieces = text.split(QLatin1Char('\n'));
    if (pieces.size() == list.size() + 1 && pieces.last().isEmpty())
        pieces.removeLast();   // texte terminé par un saut de ligne
    if (list.size() < 2 || pieces.size() != list.size()) {
        m_editor->paste();   // le même texte à chaque sélection (SC_MULTIPASTE_EACH)
        return;
    }
    replaceEach(list, pieces);
}

void MultiCursor::replaceEach(const QList<Range> &sorted, const QStringList &texts)
{
    QList<QByteArray> bytes;
    for (const QString &t : texts)
        bytes << t.toUtf8();

    m_editor->beginUndoAction();
    // De la fin vers le début : les positions des sélections précédentes restent valables.
    for (qsizetype i = sorted.size() - 1; i >= 0; --i) {
        send(m_editor, Sci::SCI_SETTARGETRANGE, sorted.at(i).start(), sorted.at(i).end());
        m_editor->SendScintilla(Sci::SCI_REPLACETARGET, static_cast<unsigned long>(bytes.at(i).size()),
                                bytes.at(i).constData());
    }
    m_editor->endUndoAction();

    QList<Range> carets;
    long delta = 0;
    for (qsizetype i = 0; i < sorted.size(); ++i) {
        const long pos = sorted.at(i).start() + delta + bytes.at(i).size();
        carets << Range{pos, pos};
        delta += bytes.at(i).size() - (sorted.at(i).end() - sorted.at(i).start());
    }
    setRanges(m_editor, carets, static_cast<int>(carets.size()) - 1);
    m_added.clear();
}
