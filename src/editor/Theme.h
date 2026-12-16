#pragma once

// Couleurs de l'éditeur : fond, marges, sélection, et une couleur par rôle syntaxique.
//
// Les styles des lexers QScintilla sont rangés par rôle d'après leur description
// (« Comment », « Double-quoted string »…) : un seul jeu de règles colore tous les lexers.

#include <QColor>
#include <QPalette>
#include <QString>

#include <array>

class QFont;
class QsciLexer;
class QsciScintilla;

class Theme
{
public:
    enum class Role { Default, Comment, Keyword, String, Number, Operator, Preprocessor,
                      Definition, Error };

    // Thèmes du catalogue (ThemeCatalog) : One Dark, One Light, ou par identifiant
    // (« dracula »…) ; un identifiant inconnu donne le thème par défaut (Dracula).
    static Theme dark();
    static Theme light();
    static Theme byName(const QString &name);

    // Rôle syntaxique d'un style de lexer, d'après sa description.
    static Role roleForStyle(const QString &description);
    QColor colorFor(Role role) const;

    // Couleurs et police de tous les styles du lexer (à faire avant setLexer).
    void applyToLexer(QsciLexer *lexer, const QFont &font) const;
    // Couleurs de l'éditeur : texte brut, marges, sélection, accolades… (après setLexer,
    // qui réinitialise les styles prédéfinis comme celui des numéros de ligne).
    void applyToEditor(QsciScintilla *editor) const;
    // Couleur d'accent de l'interface : le bleu du terminal, choisi par chaque thème (mauve
    // pour Dracula).
    QColor accent() const;
    // Palette de l'application (fenêtre, arbre, onglets) assortie au thème.
    QPalette applicationPalette() const;

    QString name;          // identifiant de la config (« gruvbox-dark »)
    QString displayName;   // nom affiché (« Gruvbox Dark »)
    QString url;           // page qui montre le thème d'origine ; vide : propre à Inkwell
    bool isDark = true;

    QColor background, foreground, caret, selection, currentLine;
    QColor marginBackground, marginForeground, foldMargin;
    QColor braceMatch, braceBad, guides, whitespace;
    QColor findMatch;   // occurrences de la recherche (indicateur TextSearch::Indicator)
    QColor windowBackground, panelBackground, highlight;
    // État Git des fichiers (arborescence) : nouveau, modifié, en conflit, ignoré.
    QColor gitAdded, gitModified, gitConflict, gitIgnored;

    QColor comment, keyword, string, number, operatorColor, preprocessor, definition, error;
    // Terminal intégré : 8 couleurs ANSI (noir … blanc) puis leurs versions vives.
    std::array<QColor, 16> ansi;
};
