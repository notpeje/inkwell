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

// Nature d'un octet d'après le style du lexer du langage.
char kindOf(const QString &language, int style)
{
    auto in = [style](std::initializer_list<int> styles) {
        return std::find(styles.begin(), styles.end(), style) != styles.end();
    };
    if (language == QLatin1String("python")) {
        if (in({1, 12}))
            return Reindenter::LineComment;
        return in({3, 4, 6, 7, 13, 16, 17, 18, 19}) ? Reindenter::String : Reindenter::Code;
    }
    if (language == QLatin1String("bash")) {
        if (style == 2)
            return Reindenter::LineComment;
        // Chaînes, $variables, `commandes`, textes « << ».
        return in({5, 6, 9, 10, 11, 12, 13}) ? Reindenter::String : Reindenter::Code;
    }
    if (language == QLatin1String("css")) {
        if (style == 9)
            return Reindenter::BlockComment;
        return in({13, 14}) ? Reindenter::String : Reindenter::Code;
    }
    if (language == QLatin1String("json")) {
        if (in({6, 7}))
            return style == 6 ? Reindenter::LineComment : Reindenter::BlockComment;
        return in({2, 3, 4, 5, 9, 10}) ? Reindenter::String : Reindenter::Code;
    }
    // C, C++, Java, JavaScript ; + 64 dans une branche inactive du préprocesseur.
    style &= 63;
    if (in({2, 15}))
        return Reindenter::LineComment;
    if (in({1, 3, 17, 18}))
        return Reindenter::BlockComment;
    return in({6, 7, 12, 13, 14, 20, 21, 22, 27}) ? Reindenter::String : Reindenter::Code;
}

// Lignes du document avec la nature de chaque octet.
QList<Reindenter::Line> sourceLines(QsciScintilla *e, const QString &language)
{
    send(e, Sci::SCI_COLOURISE, 0, -1);   // la fin du texte n'est colorée qu'à l'affichage
    auto kindAt = [e, &language](long pos) {
        return kindOf(language, static_cast<int>(send(e, Sci::SCI_GETSTYLEAT, static_cast<unsigned long>(pos))));
    };
    QList<Reindenter::Line> lines;
    for (long l = 0; l < lineCount(e); ++l) {
        const long start = lineStart(e, l);
        const long end = lineEnd(e, l);
        Reindenter::Line line;
        line.text = content(e, l).toUtf8();
        line.kinds.reserve(end - start);
        for (long p = start; p < end; ++p)
            line.kinds += kindAt(p);
        if (start > 0) {
            // Chaîne ou commentaire ouvert : la fin de ligne d'avant en fait partie.
            const char before = kindAt(start - 1);
            const char here = start < send(e, Sci::SCI_GETLENGTH) ? kindAt(start) : before;
            if (before == here && (here == Reindenter::String || here == Reindenter::BlockComment))
                line.startsIn = here;
        }
        lines << line;
    }
    return lines;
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

Reindenter::Status LineOps::reindent(QsciScintilla *editor, const QString &language)
{
    if (!Reindenter::supports(language))
        return Reindenter::Status::Unsupported;
    const QList<Range> ranges = MultiCursor::ranges(editor);
    QList<Reindenter::Span> spans;
    if (std::any_of(ranges.begin(), ranges.end(), [](const Range &r) { return !r.isEmpty(); })) {
        for (const Block &b : blocks(editor))
            spans << Reindenter::Span{b.first, b.last};
    }
    Reindenter::Options options;
    options.language = language;
    options.width = editor->indentationWidth() > 0 ? editor->indentationWidth() : editor->tabWidth();
    options.useTabs = editor->indentationsUseTabs();
    const QList<Reindenter::Line> lines = sourceLines(editor, language);
    const Reindenter::Result result = Reindenter::reindent(lines, options, spans);
    if (result.status != Reindenter::Status::Done)
        return result.status;

    // Un seul remplacement, de la première à la dernière ligne changée : des milliers de
    // petits remplacements prennent un temps qui croît comme le carré du nombre de lignes.
    Snapshot snap(editor);
    long firstChanged = -1;
    long lastChanged = -1;
    QList<long> removed;   // longueur des blancs d'origine de chaque ligne
    for (long l = 0; l < lines.size(); ++l) {
        const QByteArray &text = lines.at(l).text;
        long before = 0;
        while (before < text.size() && (text.at(before) == ' ' || text.at(before) == '\t'))
            ++before;
        removed << before;
        if (text.left(before) == result.indents.at(l))
            continue;
        if (firstChanged < 0)
            firstChanged = l;
        lastChanged = l;
        const long after = result.indents.at(l).size();
        if (after != before)
            snap.shift(l, std::min(before, after), after - before);
    }
    if (firstChanged < 0)
        return Reindenter::Status::Done;
    QString text;
    for (long l = firstChanged; l <= lastChanged; ++l) {
        text += QString::fromLatin1(result.indents.at(l)) + QString::fromUtf8(lines.at(l).text.mid(removed.at(l)));
        if (l < lastChanged)
            text += eolOf(editor, l);
    }
    editor->beginUndoAction();
    replace(editor, lineStart(editor, firstChanged), lineEnd(editor, lastChanged), text);
    editor->endUndoAction();
    snap.restore(editor);
    return Reindenter::Status::Done;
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
