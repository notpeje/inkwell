#include "editor/Theme.h"

#include "editor/EditorTab.h"
#include "editor/TextSearch.h"
#include "editor/ThemeCatalog.h"

#include <Qsci/qscilexer.h>
#include <Qsci/qsciscintilla.h>

#include <QFont>

Theme Theme::dark()
{
    return ThemeCatalog::byId(QStringLiteral("dark"));
}

Theme Theme::light()
{
    return ThemeCatalog::byId(QStringLiteral("light"));
}

Theme Theme::byName(const QString &name)
{
    return ThemeCatalog::byId(name);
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
    // Changements Git dans la marge : ajouté, modifié, supprimé.
    const std::array<QColor, 3> changes = {gitAdded, gitModified, gitConflict};
    for (int i = 0; i < 3; ++i)
        editor->SendScintilla(QsciScintillaBase::SCI_MARKERSETBACK, static_cast<unsigned long>(EditorTab::AddedMarker + i),
                              bgr(changes[static_cast<size_t>(i)]));
    // Problèmes du linter : erreur, remarque, information.
    const std::array<QColor, 3> problems = {gitConflict, gitModified, accent()};   // error : parfois blanc sur rouge
    for (int i = 0; i < 3; ++i) {
        const auto n = static_cast<unsigned long>(EditorTab::ProblemIndicator + i);
        editor->SendScintilla(QsciScintillaBase::SCI_INDICSETSTYLE, n, i == 2 ? QsciScintillaBase::INDIC_DOTS
                                                                              : QsciScintillaBase::INDIC_SQUIGGLE);
        editor->SendScintilla(QsciScintillaBase::SCI_INDICSETFORE, n, bgr(problems[static_cast<size_t>(i)]));
    }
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
    // Barres de défilement (AppStyle) de la couleur du texte édité, pas de celle des panneaux.
    QPalette palette = editor->palette();
    palette.setColor(QPalette::Base, background);
    editor->setPalette(palette);
}

QColor Theme::accent() const
{
    return ansi[4];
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
    p.setColor(QPalette::Accent, accent());
    p.setColor(QPalette::Mid, selection);
    p.setColor(QPalette::Dark, windowBackground.darker(130));
    p.setColor(QPalette::Light, background.lighter(130));
    p.setColor(QPalette::Disabled, QPalette::Text, marginForeground);
    p.setColor(QPalette::Disabled, QPalette::WindowText, marginForeground);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, marginForeground);
    return p;
}
