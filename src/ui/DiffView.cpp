#include "ui/DiffView.h"

#include "editor/CodeFont.h"

#include <Qsci/qscilexerdiff.h>

#include <QMouseEvent>
#include <QRegularExpression>

#include <algorithm>

DiffView::DiffView(QWidget *parent)
    : QsciScintilla(parent)
    , m_lexer(new QsciLexerDiff(this))
{
    // Texte en lecture seule, coloration des diffs, sans marges.
    setReadOnly(true);
    setFrameShape(QFrame::NoFrame);
    setMarginWidth(0, 0);
    setMarginWidth(1, 0);
    setMarginWidth(2, 0);
    setCaretLineVisible(false);
    SendScintilla(SCI_SETMARGINLEFT, 0UL, 12L);
    setWrapMode(WrapNone);
    setUtf8(true);
}

void DiffView::setTheme(const Theme &theme)
{
    const QFont font = CodeFont::withoutLigatures(CodeFont::font());   // « +++ » et « --- » tels quels
    theme.applyToLexer(m_lexer, font);
    m_lexer->setColor(theme.comment, QsciLexerDiff::Comment);
    m_lexer->setColor(theme.keyword, QsciLexerDiff::Command);
    m_lexer->setColor(theme.definition, QsciLexerDiff::Header);
    m_lexer->setColor(theme.operatorColor, QsciLexerDiff::Position);
    m_lexer->setColor(theme.gitAdded, QsciLexerDiff::LineAdded);
    m_lexer->setColor(theme.gitConflict, QsciLexerDiff::LineRemoved);
    m_lexer->setColor(theme.gitModified, QsciLexerDiff::LineChanged);
    setLexer(m_lexer);
    theme.applyToEditor(this);
}

void DiffView::showText(const QString &text)
{
    if (text == this->text())
        return;
    setReadOnly(false);
    setText(text);
    setReadOnly(true);
    setCursorPosition(0, 0);
}

int DiffView::newLineAt(const QString &diff, int diffLine)
{
    static const QRegularExpression hunk(QStringLiteral("^@@ -\\d+(?:,\\d+)? \\+(\\d+)(?:,\\d+)? @@"));
    int next = 0;   // ligne du nouveau fichier à la prochaine ligne du diff ; 0 : avant un bloc
    int index = 0;
    for (const QStringView line : qTokenize(diff, QLatin1Char('\n'))) {
        const QRegularExpressionMatch m = hunk.matchView(line);
        if (m.hasMatch())
            next = std::max(1, m.capturedView(1).toInt());
        if (index == diffLine)
            return next;
        if (next > 0 && !m.hasMatch() && (line.startsWith(QLatin1Char('+')) || line.startsWith(QLatin1Char(' '))))
            ++next;
        ++index;
    }
    return next;
}

void DiffView::mouseReleaseEvent(QMouseEvent *event)
{
    QsciScintilla::mouseReleaseEvent(event);
    if (event->button() != Qt::LeftButton || hasSelectedText() || event->modifiers() != Qt::NoModifier)
        return;
    const int line = lineAt(event->position().toPoint());
    const int target = line < 0 ? 0 : newLineAt(text(), line);
    if (target > 0)
        Q_EMIT lineClicked(target);
}
