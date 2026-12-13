#include "editor/Theme.h"

#include "editor/TextSearch.h"

#include <Qsci/qscilexer.h>
#include <Qsci/qsciscintilla.h>

#include <QFont>

Theme Theme::dark()
{
    // Tons proches du thème « One Dark » d'Atom.
    Theme t;
    t.name = QStringLiteral("dark");
    t.isDark = true;
    t.background = QColor(0x28, 0x2c, 0x34);
    t.foreground = QColor(0xab, 0xb2, 0xbf);
    t.caret = QColor(0x52, 0x8b, 0xff);
    t.selection = QColor(0x3e, 0x44, 0x51);
    t.currentLine = QColor(0x2f, 0x33, 0x3d);
    t.marginBackground = t.background;
    t.marginForeground = QColor(0x63, 0x6d, 0x83);
    t.foldMargin = t.background;
    t.braceMatch = QColor(0x51, 0x5a, 0x6b);
    t.braceBad = QColor(0xe0, 0x6c, 0x75);
    t.guides = QColor(0x3b, 0x40, 0x48);
    t.whitespace = QColor(0x4b, 0x52, 0x63);
    t.findMatch = QColor(0xe5, 0xc0, 0x7b);
    t.windowBackground = QColor(0x21, 0x25, 0x2b);
    t.panelBackground = QColor(0x21, 0x25, 0x2b);
    t.highlight = QColor(0x2c, 0x51, 0x8f);
    t.gitAdded = QColor(0x73, 0xc9, 0x90);
    t.gitModified = QColor(0xe2, 0xc0, 0x8d);
    t.gitConflict = QColor(0xe0, 0x6c, 0x75);
    t.gitIgnored = QColor(0x5c, 0x63, 0x70);

    t.comment = QColor(0x5c, 0x63, 0x70);
    t.keyword = QColor(0xc6, 0x78, 0xdd);
    t.string = QColor(0x98, 0xc3, 0x79);
    t.number = QColor(0xd1, 0x9a, 0x66);
    t.operatorColor = QColor(0x56, 0xb6, 0xc2);
    t.preprocessor = QColor(0xe5, 0xc0, 0x7b);
    t.definition = QColor(0x61, 0xaf, 0xef);
    t.error = QColor(0xe0, 0x6c, 0x75);
    return t;
}

Theme Theme::light()
{
    // Tons proches du thème « One Light » d'Atom.
    Theme t;
    t.name = QStringLiteral("light");
    t.isDark = false;
    t.background = QColor(0xfa, 0xfa, 0xfa);
    t.foreground = QColor(0x38, 0x3a, 0x42);
    t.caret = QColor(0x52, 0x6f, 0xff);
    t.selection = QColor(0xe5, 0xe5, 0xe6);
    t.currentLine = QColor(0xf0, 0xf0, 0xf1);
    t.marginBackground = t.background;
    t.marginForeground = QColor(0x9d, 0x9d, 0x9f);
    t.foldMargin = t.background;
    t.braceMatch = QColor(0xd0, 0xd0, 0xd4);
    t.braceBad = QColor(0xe4, 0x56, 0x49);
    t.guides = QColor(0xe6, 0xe6, 0xe8);
    t.whitespace = QColor(0xc8, 0xc8, 0xcc);
    t.findMatch = QColor(0xc1, 0x84, 0x01);
    t.windowBackground = QColor(0xea, 0xea, 0xeb);
    t.panelBackground = QColor(0xf0, 0xf0, 0xf1);
    t.highlight = QColor(0xc6, 0xd6, 0xf7);
    t.gitAdded = QColor(0x2d, 0xb4, 0x48);
    t.gitModified = QColor(0xc1, 0x84, 0x01);
    t.gitConflict = QColor(0xe4, 0x56, 0x49);
    t.gitIgnored = QColor(0xa0, 0xa1, 0xa7);

    t.comment = QColor(0xa0, 0xa1, 0xa7);
    t.keyword = QColor(0xa6, 0x26, 0xa4);
    t.string = QColor(0x50, 0xa1, 0x4f);
    t.number = QColor(0x98, 0x68, 0x01);
    t.operatorColor = QColor(0x01, 0x84, 0xbc);
    t.preprocessor = QColor(0xc1, 0x84, 0x01);
    t.definition = QColor(0x40, 0x78, 0xf2);
    t.error = QColor(0xe4, 0x56, 0x49);
    return t;
}

Theme Theme::byName(const QString &name)
{
    return name == QLatin1String("light") ? light() : dark();
}

Theme::Role Theme::roleForStyle(const QString &description)
{
    const QString d = description.toLower();
    auto has = [&d](const char *word) { return d.contains(QLatin1String(word)); };

    // L'ordre compte : « Comment keyword » est un commentaire, « Unclosed string » une chaîne.
    if (has("comment") || has("inactive"))
        return Role::Comment;
    if (has("error") || has("bad "))
        return Role::Error;
    if (has("string") || has("character") || has("quote") || has("here document")
        || has("regular expression") || has("backtick") || has("code") || has("literal")
        || has("cdata"))
        return Role::String;
    if (has("number") || has("escape") || has("entity"))
        return Role::Number;
    if (has("pre-processor") || has("preprocessor") || has("decorator") || has("directive")
        || has("expansion") || has("scalar") || has("variable") || has("annotation")
        || has("reference"))
        return Role::Preprocessor;
    if (has("keyword") || has("tag") || has("header") || has("section") || has("command")
        || has("emphasis") || has("list item") || has("type") || has("rule") || has("important"))
        return Role::Keyword;
    if (has("operator") || has("assignment") || has("punctuation") || has("delimiter")
        || has("block marker"))
        return Role::Operator;
    if (has("class") || has("function") || has("method") || has("attribute") || has("property")
        || has("key") || has("link") || has("label") || has("target") || has("selector")
        || has("element"))
        return Role::Definition;
    return Role::Default;
}

QColor Theme::colorFor(Role role) const
{
    switch (role) {
    case Role::Comment: return comment;
    case Role::Keyword: return keyword;
    case Role::String: return string;
    case Role::Number: return number;
    case Role::Operator: return operatorColor;
    case Role::Preprocessor: return preprocessor;
    case Role::Definition: return definition;
    case Role::Error: return error;
    case Role::Default: break;
    }
    return foreground;
}

void Theme::applyToLexer(QsciLexer *lexer, const QFont &font) const
{
    lexer->setDefaultFont(font);
    lexer->setDefaultColor(foreground);
    lexer->setDefaultPaper(background);
    lexer->setFont(font);          // style -1 : tous les styles
    lexer->setPaper(background);
    lexer->setColor(foreground);
    // Les styles sont numérotés sur 8 bits ; seuls ceux qui ont une description existent.
    for (int style = 0; style < 256; ++style) {
        const QString description = lexer->description(style);
        if (!description.isEmpty())
            lexer->setColor(colorFor(roleForStyle(description)), style);
    }
}

void Theme::applyToEditor(QsciScintilla *editor) const
{
    // Texte sans lexer : style par défaut recopié dans tous les styles (STYLECLEARALL),
    // puis les styles prédéfinis (marges, accolades) sont posés par-dessus.
    if (!editor->lexer()) {
        editor->SendScintilla(QsciScintillaBase::SCI_STYLESETFORE,
                              QsciScintillaBase::STYLE_DEFAULT, foreground);
        editor->SendScintilla(QsciScintillaBase::SCI_STYLESETBACK,
                              QsciScintillaBase::STYLE_DEFAULT, background);
        editor->SendScintilla(QsciScintillaBase::SCI_STYLECLEARALL);
    }
    editor->setCaretForegroundColor(caret);
    editor->setCaretLineBackgroundColor(currentLine);
    editor->setSelectionBackgroundColor(selection);
    // Sélections et curseurs supplémentaires (multi-curseur) : mêmes couleurs.
    auto bgr = [](const QColor &c) { return static_cast<long>(c.red() | (c.green() << 8) | (c.blue() << 16)); };
    editor->SendScintilla(QsciScintillaBase::SCI_SETADDITIONALSELBACK, static_cast<unsigned long>(bgr(selection)));
    editor->SendScintilla(QsciScintillaBase::SCI_SETADDITIONALCARETFORE, static_cast<unsigned long>(bgr(caret)));
    editor->resetSelectionForegroundColor();   // la sélection garde les couleurs syntaxiques
    // Occurrences de la recherche : boîte arrondie translucide, sous le texte.
    const auto ind = static_cast<unsigned long>(TextSearch::Indicator);
    editor->SendScintilla(QsciScintillaBase::SCI_INDICSETSTYLE, ind, QsciScintillaBase::INDIC_ROUNDBOX);
    editor->SendScintilla(QsciScintillaBase::SCI_INDICSETFORE, ind, bgr(findMatch));
    editor->SendScintilla(QsciScintillaBase::SCI_INDICSETALPHA, ind, isDark ? 60L : 80L);
    editor->SendScintilla(QsciScintillaBase::SCI_INDICSETOUTLINEALPHA, ind, 180L);
    editor->SendScintilla(QsciScintillaBase::SCI_INDICSETUNDER, ind, 1L);
    editor->setMarginsBackgroundColor(marginBackground);
    editor->setMarginsForegroundColor(marginForeground);
    editor->setFoldMarginColors(foldMargin, foldMargin);
    // Marqueurs de pliage (numéros 25 à 31 dans Scintilla).
    for (unsigned long marker = QsciScintillaBase::SC_MARKNUM_FOLDEREND;
         marker <= QsciScintillaBase::SC_MARKNUM_FOLDEROPEN; ++marker) {
        editor->SendScintilla(QsciScintillaBase::SCI_MARKERSETFORE, marker, marginBackground);
        editor->SendScintilla(QsciScintillaBase::SCI_MARKERSETBACK, marker, marginForeground);
    }
    editor->setMatchedBraceBackgroundColor(braceMatch);
    editor->setMatchedBraceForegroundColor(foreground);
    editor->setUnmatchedBraceBackgroundColor(background);
    editor->setUnmatchedBraceForegroundColor(braceBad);
    editor->setIndentationGuidesBackgroundColor(background);
    editor->setIndentationGuidesForegroundColor(guides);
    editor->setWhitespaceForegroundColor(whitespace);
    editor->setEdgeColor(guides);
}

QPalette Theme::applicationPalette() const
{
    QPalette p;
    p.setColor(QPalette::Window, windowBackground);
    p.setColor(QPalette::WindowText, foreground);
    p.setColor(QPalette::Base, panelBackground);
    p.setColor(QPalette::AlternateBase, background);
    p.setColor(QPalette::Text, foreground);
    p.setColor(QPalette::Button, windowBackground);
    p.setColor(QPalette::ButtonText, foreground);
    p.setColor(QPalette::ToolTipBase, background);
    p.setColor(QPalette::ToolTipText, foreground);
    p.setColor(QPalette::PlaceholderText, comment);
    p.setColor(QPalette::Highlight, highlight);
    p.setColor(QPalette::HighlightedText, isDark ? QColor(Qt::white) : foreground);
    p.setColor(QPalette::BrightText, error);
    p.setColor(QPalette::Link, definition);
    p.setColor(QPalette::Mid, selection);
    p.setColor(QPalette::Dark, windowBackground.darker(130));
    p.setColor(QPalette::Light, background.lighter(130));
    p.setColor(QPalette::Disabled, QPalette::Text, marginForeground);
    p.setColor(QPalette::Disabled, QPalette::WindowText, marginForeground);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, marginForeground);
    return p;
}
