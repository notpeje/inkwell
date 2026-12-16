#include "editor/CodeHighlighter.h"

#include "editor/LexerFactory.h"

#include <Qsci/qscilexer.h>
#include <Qsci/qsciscintilla.h>

#include <QStringList>

#include <algorithm>
#include <utility>

namespace {

using Sci = QsciScintillaBase;

const QString Prompt = QStringLiteral(">>>");
const QString Continuation = QStringLiteral("...");

bool isPrompt(const QString &line, const QString &prompt)
{
    return line == prompt || line.startsWith(prompt + QLatin1Char(' '));
}

} // namespace

CodeHighlighter::CodeHighlighter() = default;
CodeHighlighter::~CodeHighlighter() = default;

void CodeHighlighter::setTheme(const Theme &theme)
{
    m_theme = theme;
    m_cache.clear();
    m_current.clear();
}

QString CodeHighlighter::languageForTag(const QString &tag)
{
    static const QHash<QString, QString> aliases = {
        {QStringLiteral("python3"), QStringLiteral("python")}, {QStringLiteral("shell"), QStringLiteral("bash")},
        {QStringLiteral("zsh"), QStringLiteral("bash")},       {QStringLiteral("c++"), QStringLiteral("cpp")},
        {QStringLiteral("make"), QStringLiteral("makefile")},
    };
    const QString id = tag.trimmed().toLower();
    if (id.isEmpty() || id.contains(QLatin1Char('/')))
        return {};
    if (const auto it = aliases.constFind(id); it != aliases.cend())
        return *it;
    // Sinon une extension : « py », « js », « yml »…
    return LexerFactory::language(id) ? id : LexerFactory::languageForFile(QStringLiteral("code.") + id);
}

QList<CodeHighlighter::Span> CodeHighlighter::highlight(const QString &tag, const QString &code)
{
    if (code.size() > MaxCodeSize)
        return {};
    const QString language = languageForTag(tag);
    const bool session = (tag.isEmpty() || tag == QLatin1String("pycon") || language == QLatin1String("python"))
                         && isPrompt(code.section(QLatin1Char('\n'), 0, 0), Prompt);
    if (!session && language.isEmpty())
        return {};
    const QString key = (session ? Prompt : language) + QLatin1Char('\n') + code;
    if (const auto it = m_current.constFind(key); it != m_current.cend())
        return *it;
    const auto old = m_cache.constFind(key);
    const QList<Span> spans = old != m_cache.cend() ? *old : session ? lexSession(code) : lex(language, code);
    m_current.insert(key, spans);
    return spans;
}

void CodeHighlighter::endPass()
{
    m_cache = std::move(m_current);
    m_current.clear();
}

QList<CodeHighlighter::Span> CodeHighlighter::lex(const QString &language, const QString &code)
{
    if (!m_editor) {
        m_editor = std::make_unique<QsciScintilla>();
        m_editor->setUtf8(true);
        m_editor->SendScintilla(Sci::SCI_SETUNDOCOLLECTION, 0UL);
    }
    QsciLexer *&lexer = m_lexers[language];
    if (!lexer)
        lexer = LexerFactory::createLexer(language, m_editor.get());
    if (!lexer)
        return {};
    if (m_editor->lexer() != lexer)
        m_editor->setLexer(lexer);
    // Comme EditorTab : `…` de JavaScript, aussi sur plusieurs lignes.
    if (language == QLatin1String("javascript"))
        m_editor->SendScintilla(Sci::SCI_SETPROPERTY, "lexer.cpp.backquoted.strings", "1");
    m_editor->setText(code);
    m_editor->SendScintilla(Sci::SCI_COLOURISE, 0UL, -1L);

    QHash<int, QColor> colors;   // par style
    QList<Span> spans;
    long byte = 0;   // Scintilla compte en octets UTF-8
    for (int i = 0; i < code.size();) {
        const bool pair = code.at(i).isHighSurrogate() && i + 1 < code.size() && code.at(i + 1).isLowSurrogate();
        const int length = pair ? 2 : 1;
        const int style = int(m_editor->SendScintilla(Sci::SCI_GETSTYLEAT, static_cast<unsigned long>(byte))) & 0xff;
        auto color = colors.constFind(style);
        if (color == colors.cend())
            color = colors.insert(style, m_theme.colorFor(Theme::roleForStyle(lexer->description(style))));
        if (*color != m_theme.foreground && !code.at(i).isSpace()) {
            if (!spans.isEmpty() && spans.last().start + spans.last().length == i && spans.last().color == *color)
                spans.last().length += length;
            else
                spans << Span{i, length, *color};
        }
        const ushort unit = code.at(i).unicode();
        byte += pair ? 4 : unit < 0x80 ? 1 : unit < 0x800 ? 2 : 3;
        i += length;
    }
    return spans;
}

QList<CodeHighlighter::Span> CodeHighlighter::lexSession(const QString &code)
{
    struct Line { int from; int to; int length; };   // début dans la session, début dans le code tapé
    QList<Line> typed;
    QList<Span> spans;
    QString source;
    int position = 0;
    bool input = false;
    const QStringList lines = code.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        input = isPrompt(line, Prompt) || (input && isPrompt(line, Continuation));
        if (input) {
            spans << Span{position, 3, m_theme.comment};
            const QString text = line.mid(4);
            typed << Line{position + 4, int(source.size()), int(text.size())};
            source += text + QLatin1Char('\n');
        }
        position += int(line.size()) + 1;
    }
    // Les deux listes sont dans l'ordre ; un passage peut couvrir plusieurs lignes ("""…""").
    qsizetype first = 0;
    for (const Span &span : lex(QStringLiteral("python"), source)) {
        while (first < typed.size() && typed.at(first).to + typed.at(first).length <= span.start)
            ++first;
        for (qsizetype i = first; i < typed.size() && typed.at(i).to < span.start + span.length; ++i) {
            const Line &line = typed.at(i);
            const int from = std::max(span.start, line.to);
            const int to = std::min(span.start + span.length, line.to + line.length);
            if (to > from)
                spans << Span{line.from + from - line.to, to - from, span.color};
        }
    }
    return spans;
}
