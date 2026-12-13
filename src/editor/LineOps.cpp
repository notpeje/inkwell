#include "editor/LineOps.h"

#include "editor/MultiCursor.h"

#include <Qsci/qsciscintilla.h>

#include <QList>
#include <QStringList>

#include <algorithm>

namespace {

using Sci = QsciScintillaBase;
using Range = MultiCursor::Range;

long send(const QsciScintilla *e, unsigned int msg, unsigned long w = 0, long l = 0)
{
    return e->SendScintilla(msg, w, l);
}

long lineCount(const QsciScintilla *e)
{
    return send(e, Sci::SCI_GETLINECOUNT);
}

long lineOf(const QsciScintilla *e, long pos)
{
    return send(e, Sci::SCI_LINEFROMPOSITION, static_cast<unsigned long>(pos));
}

// Début de ligne ; fin du document après la dernière ligne.
long lineStart(const QsciScintilla *e, long line)
{
    if (line >= lineCount(e))
        return send(e, Sci::SCI_GETLENGTH);
    return send(e, Sci::SCI_POSITIONFROMLINE, static_cast<unsigned long>(line));
}

long lineEnd(const QsciScintilla *e, long line)
{
    return send(e, Sci::SCI_GETLINEENDPOSITION, static_cast<unsigned long>(line));
}

QString textRange(const QsciScintilla *e, long from, long to)
{
    return e->text(static_cast<int>(from), static_cast<int>(to));
}

// Contenu d'une ligne, sans fin de ligne.
QString content(const QsciScintilla *e, long line)
{
    return textRange(e, lineStart(e, line), lineEnd(e, line));
}

// Fin de ligne d'une ligne (vide pour la dernière).
QString eolOf(const QsciScintilla *e, long line)
{
    return textRange(e, lineEnd(e, line), lineStart(e, line + 1));
}

QString eolString(const QsciScintilla *e)
{
    switch (e->eolMode()) {
    case QsciScintilla::EolWindows:
        return QStringLiteral("\r\n");
    case QsciScintilla::EolMac:
        return QStringLiteral("\r");
    default:
        return QStringLiteral("\n");
    }
}

void replace(QsciScintilla *e, long from, long to, const QString &text)
{
    const QByteArray bytes = text.toUtf8();
    send(e, Sci::SCI_SETTARGETRANGE, static_cast<unsigned long>(from), to);
    e->SendScintilla(Sci::SCI_REPLACETARGET, static_cast<unsigned long>(bytes.size()), bytes.constData());
}

// Nombre d'octets UTF-8 des n premiers caractères.
long bytesOf(const QString &s, qsizetype n)
{
    return s.left(n).toUtf8().size();
}

qsizetype indentLength(const QString &s)
{
    qsizetype i = 0;
    while (i < s.size() && (s.at(i) == QLatin1Char(' ') || s.at(i) == QLatin1Char('\t')))
        ++i;
    return i;
}

bool isBlank(const QString &s)
{
    return s.trimmed().isEmpty();
}

struct Block
{
    long first;
    long last;
};

// Blocs de lignes couverts par les sélections, triés et fusionnés.
QList<Block> blocks(const QsciScintilla *e)
{
    QList<Block> list;
    for (const Range &r : MultiCursor::ranges(e)) {
        const long first = lineOf(e, r.start());
        long last = lineOf(e, r.end());
        if (!r.isEmpty() && last > first && r.end() == lineStart(e, last))
            --last;   // sélection finie en début de ligne : cette ligne n'en fait pas partie
        list << Block{first, last};
    }
    std::sort(list.begin(), list.end(), [](const Block &a, const Block &b) { return a.first < b.first; });
    QList<Block> merged;
    for (const Block &b : list) {
        if (!merged.isEmpty() && b.first <= merged.last().last + 1)
            merged.last().last = std::max(merged.last().last, b.last);
        else
            merged << b;
    }
    return merged;
}

// Sélections notées en (ligne, octet dans la ligne) : elles survivent aux changements
// faits ailleurs dans le document.
struct LinePos
{
    long line;
    long index;
};

struct Snapshot
{
    QList<std::pair<LinePos, LinePos>> ranges;   // ancre, curseur
    int main = 0;

    explicit Snapshot(const QsciScintilla *e)
        : main(MultiCursor::mainIndex(e))
    {
        auto at = [e](long pos) {
            const long line = lineOf(e, pos);
            return LinePos{line, pos - lineStart(e, line)};
        };
        for (const Range &r : MultiCursor::ranges(e))
            ranges << std::pair{at(r.anchor), at(r.caret)};
    }

    template<typename Fn>
    void forEach(Fn fn)
    {
        for (auto &[anchor, caret] : ranges) {
            fn(anchor);
            fn(caret);
        }
    }

    // n octets insérés (n > 0) ou retirés (n < 0) à l'octet at de la ligne.
    // stayBefore : une position exactement à cet endroit ne bouge pas.
    void shift(long line, long at, long n, bool stayBefore = false)
    {
        forEach([&](LinePos &p) {
            if (p.line != line)
                return;
            if (n > 0) {
                if (p.index > at || (p.index == at && at > 0 && !stayBefore))
                    p.index += n;
            } else if (p.index > at) {
                p.index = std::max(at, p.index + n);
            }
        });
    }

    void restore(QsciScintilla *e) const
    {
        auto pos = [e](const LinePos &p) {
            const long line = std::clamp(p.line, 0L, lineCount(e) - 1);
            return std::min(lineStart(e, line) + p.index, lineEnd(e, line));
        };
        QList<Range> list;
        for (const auto &[anchor, caret] : ranges)
            list << Range{pos(anchor), pos(caret)};
        MultiCursor::setRanges(e, list, main);
    }
};

void toggleLineComment(QsciScintilla *e, const Block &b, const QString &token, Snapshot &snap)
{
    QList<long> lines;
    for (long l = b.first; l <= b.last; ++l) {
        if (!isBlank(content(e, l)))
            lines << l;
    }
    if (lines.isEmpty())
        return;
    bool allCommented = true;
    qsizetype minIndent = -1;
    for (long l : lines) {
        const QString c = content(e, l);
        const qsizetype ind = indentLength(c);
        allCommented = allCommented && c.mid(ind).startsWith(token);
        minIndent = minIndent < 0 ? ind : std::min(minIndent, ind);
    }
    for (long l : lines) {
        const QString c = content(e, l);
        const long start = lineStart(e, l);
        if (allCommented) {
            const qsizetype ind = indentLength(c);
            qsizetype n = token.size();
            if (c.mid(ind + n).startsWith(QLatin1Char(' ')))
                ++n;
            const long at = bytesOf(c, ind);
            const long len = bytesOf(c, ind + n) - at;
            replace(e, start + at, start + at + len, QString());
            snap.shift(l, at, -len);
        } else {
            const QString ins = token + QLatin1Char(' ');
            const long at = bytesOf(c, minIndent);
            replace(e, start + at, start + at, ins);
            snap.shift(l, at, ins.toUtf8().size());
        }
    }
}

void toggleBlockComment(QsciScintilla *e, const Block &b, const QString &open, const QString &close, Snapshot &snap)
{
    long firstLine = -1;
    long lastLine = -1;
    for (long l = b.first; l <= b.last; ++l) {
        if (!isBlank(content(e, l))) {
            if (firstLine < 0)
                firstLine = l;
            lastLine = l;
        }
    }
    if (firstLine < 0)
        return;
    const QString first = content(e, firstLine);
    const QString last = content(e, lastLine);
    const qsizetype ind = indentLength(first);
    const qsizetype lastEnd = last.size() - (last.size() - last.trimmed().size() - indentLength(last));
    const bool sameLineRoom = firstLine != lastLine || lastEnd - ind >= open.size() + close.size();
    const bool commented = first.mid(ind).startsWith(open) && last.left(lastEnd).endsWith(close) && sameLineRoom;

    // La fin d'abord : sur une seule ligne, le début reste à sa place.
    if (commented) {
        qsizetype endAt = lastEnd - close.size();
        if (endAt > 0 && last.at(endAt - 1) == QLatin1Char(' '))
            --endAt;
        const long at = bytesOf(last, endAt);
        const long len = bytesOf(last, lastEnd) - at;
        replace(e, lineStart(e, lastLine) + at, lineStart(e, lastLine) + at + len, QString());
        snap.shift(lastLine, at, -len);

        const QString f = content(e, firstLine);
        qsizetype n = open.size();
        if (f.mid(ind + n).startsWith(QLatin1Char(' ')))
            ++n;
        const long fAt = bytesOf(f, ind);
        const long fLen = bytesOf(f, ind + n) - fAt;
        replace(e, lineStart(e, firstLine) + fAt, lineStart(e, firstLine) + fAt + fLen, QString());
        snap.shift(firstLine, fAt, -fLen);
    } else {
        const QString closing = QLatin1Char(' ') + close;
        const long at = bytesOf(last, lastEnd);
        replace(e, lineStart(e, lastLine) + at, lineStart(e, lastLine) + at, closing);
        snap.shift(lastLine, at, closing.toUtf8().size(), true);

        const QString opening = open + QLatin1Char(' ');
        const long fAt = bytesOf(first, ind);
        replace(e, lineStart(e, firstLine) + fAt, lineStart(e, firstLine) + fAt, opening);
        snap.shift(firstLine, fAt, opening.toUtf8().size());
    }
}

} // namespace

bool LineOps::toggleComments(QsciScintilla *editor, const CommentSyntax &syntax)
{
    const bool block = !syntax.blockStart.isEmpty() && !syntax.blockEnd.isEmpty();
    if (syntax.line.isEmpty() && !block)
        return false;
    Snapshot snap(editor);
    const QList<Block> list = blocks(editor);
    editor->beginUndoAction();
    for (const Block &b : list) {   // le nombre de lignes ne change pas : ordre indifférent
        if (!syntax.line.isEmpty())
            toggleLineComment(editor, b, syntax.line, snap);
        else
            toggleBlockComment(editor, b, syntax.blockStart, syntax.blockEnd, snap);
    }
    editor->endUndoAction();
    snap.restore(editor);
    return true;
}

void LineOps::deleteLines(QsciScintilla *editor)
{
    const QList<Block> list = blocks(editor);
    // Colonne du curseur de chaque bloc (celui de la sélection principale s'il y est).
    const QList<Range> ranges = MultiCursor::ranges(editor);
    const Range mainRange = ranges.at(MultiCursor::mainIndex(editor));
    QList<long> columns;
    for (const Block &b : list) {
        Range r = mainRange;
        const long mainLine = lineOf(editor, r.caret);
        if (mainLine < b.first || mainLine > b.last) {
            for (const Range &other : ranges) {
                const long l = lineOf(editor, other.caret);
                if (l >= b.first && l <= b.last) {
                    r = other;
                    break;
                }
            }
        }
        columns << send(editor, Sci::SCI_GETCOLUMN, static_cast<unsigned long>(r.caret));
    }

    editor->beginUndoAction();
    for (qsizetype i = list.size() - 1; i >= 0; --i) {
        const Block &b = list.at(i);
        long from = lineStart(editor, b.first);
        const long to = lineStart(editor, b.last + 1);
        if (b.last >= lineCount(editor) - 1 && b.first > 0)
            from = lineEnd(editor, b.first - 1);   // dernière ligne : retirer la fin de ligne d'avant
        replace(editor, from, to, QString());
    }
    editor->endUndoAction();

    QList<Range> carets;
    long removed = 0;
    for (qsizetype i = 0; i < list.size(); ++i) {
        const long line = std::clamp(list.at(i).first - removed, 0L, lineCount(editor) - 1);
        const long pos = send(editor, Sci::SCI_FINDCOLUMN, static_cast<unsigned long>(line), columns.at(i));
        if (carets.isEmpty() || carets.last().caret != pos)
            carets << Range{pos, pos};
        removed += list.at(i).last - list.at(i).first + 1;
    }
    MultiCursor::setRanges(editor, carets, static_cast<int>(carets.size()) - 1);
}

bool LineOps::moveLines(QsciScintilla *editor, int direction)
{
    const QList<Block> list = blocks(editor);
    if ((direction < 0 && list.first().first == 0) || (direction > 0 && list.last().last >= lineCount(editor) - 1))
        return false;
    Snapshot snap(editor);

    editor->beginUndoAction();
    for (const Block &b : list) {
        // Échange du bloc et de la ligne voisine ; chaque fin de ligne reste à sa place,
        // la longueur du passage ne change pas.
        const long lo = direction < 0 ? b.first - 1 : b.first;
        const long hi = direction < 0 ? b.last : b.last + 1;
        QStringList contents;
        QStringList eols;
        for (long l = lo; l <= hi; ++l) {
            contents << content(editor, l);
            eols << eolOf(editor, l);
        }
        if (direction < 0)
            contents.move(0, contents.size() - 1);
        else
            contents.move(contents.size() - 1, 0);
        QString text;
        for (qsizetype i = 0; i < contents.size(); ++i)
            text += contents.at(i) + eols.at(i);
        replace(editor, lineStart(editor, lo), lineStart(editor, hi + 1), text);
    }
    editor->endUndoAction();

    snap.forEach([&](LinePos &p) {
        for (const Block &b : list) {
            if (p.line >= b.first && p.line <= b.last) {
                p.line += direction;
                return;
            }
        }
    });
    snap.restore(editor);
    return true;
}

void LineOps::duplicateLines(QsciScintilla *editor)
{
    const QList<Block> list = blocks(editor);
    Snapshot snap(editor);
    const QString eol = eolString(editor);

    editor->beginUndoAction();
    for (qsizetype i = list.size() - 1; i >= 0; --i) {
        const Block &b = list.at(i);
        const QString text = textRange(editor, lineStart(editor, b.first), lineEnd(editor, b.last));
        const long at = lineEnd(editor, b.last);
        replace(editor, at, at, eol + text);
    }
    editor->endUndoAction();

    // Les sélections d'un bloc passent sur sa copie, décalées des copies au-dessus.
    snap.forEach([&](LinePos &p) {
        long added = 0;
        for (const Block &b : list) {
            const long size = b.last - b.first + 1;
            if (p.line >= b.first && p.line <= b.last) {
                p.line += added + size;
                return;
            }
            added += size;
        }
    });
    snap.restore(editor);
}

void LineOps::joinLines(QsciScintilla *editor)
{
    QList<Block> list = blocks(editor);
    const long count = lineCount(editor);
    for (Block &b : list) {
        if (b.first == b.last)
            b.last = std::min(b.first + 1, count - 1);
    }
    // Un bloc étendu peut toucher le suivant : fusion.
    QList<Block> merged;
    for (const Block &b : list) {
        if (!merged.isEmpty() && b.first <= merged.last().last)
            merged.last().last = std::max(merged.last().last, b.last);
        else
            merged << b;
    }

    // Texte joint de chaque bloc et octet du dernier point de jonction.
    QStringList texts;
    QList<long> joinPoints;
    for (const Block &b : merged) {
        QString joined = content(editor, b.first);
        long point = joined.toUtf8().size();
        for (long l = b.first + 1; l <= b.last; ++l) {
            while (!joined.isEmpty() && joined.back().isSpace())
                joined.chop(1);
            point = joined.toUtf8().size();
            const QString next = content(editor, l);
            const QString rest = next.mid(indentLength(next));
            if (!joined.isEmpty() && !rest.isEmpty())
                joined += QLatin1Char(' ');
            joined += rest;
        }
        texts << joined;
        joinPoints << point;
    }

    editor->beginUndoAction();
    for (qsizetype i = merged.size() - 1; i >= 0; --i) {
        const Block &b = merged.at(i);
        if (b.first != b.last)   // dernière ligne seule : rien à joindre
            replace(editor, lineStart(editor, b.first), lineEnd(editor, b.last), texts.at(i));
    }
    editor->endUndoAction();

    QList<Range> carets;
    long removed = 0;
    for (qsizetype i = 0; i < merged.size(); ++i) {
        const long line = merged.at(i).first - removed;
        const long pos = std::min(lineStart(editor, line) + joinPoints.at(i), lineEnd(editor, line));
        carets << Range{pos, pos};
        removed += merged.at(i).last - merged.at(i).first;
    }
    MultiCursor::setRanges(editor, carets, static_cast<int>(carets.size()) - 1);
}

void LineOps::selectLines(QsciScintilla *editor)
{
    QList<Range> list;
    for (const Range &r : MultiCursor::ranges(editor))
        list << Range{lineStart(editor, lineOf(editor, r.start())), lineStart(editor, lineOf(editor, r.end()) + 1)};
    MultiCursor::setRanges(editor, list, MultiCursor::mainIndex(editor));
}
