#pragma once

// Opérations sur les lignes, pour toutes les sélections à la fois. Chaque sélection
// couvre un bloc de lignes ; une sélection qui finit en début de ligne n'en prend pas
// cette dernière ligne ; des blocs qui se touchent sont fusionnés.
// Chaque opération est une seule action d'annulation.

#include "editor/Reindenter.h"

#include <QString>

class QsciScintilla;

class LineOps
{
public:
    // Syntaxe de commentaire d'un langage (voir LexerFactory::Language).
    struct CommentSyntax
    {
        QString line;         // « // », « # »… vide si le langage n'en a pas
        QString blockStart;   // « /* », « <!-- »… utilisés sans commentaire de ligne
        QString blockEnd;
    };

    // editor:toggle-line-comments : commente les lignes non vides de chaque bloc au niveau
    // du moins indenté, ou les décommente si elles le sont toutes. Sans commentaire de
    // ligne, entoure le bloc du commentaire de bloc. false si le langage n'en a aucun.
    static bool toggleComments(QsciScintilla *editor, const CommentSyntax &syntax);
    // editor:auto-indent : réindente les lignes sélectionnées, ou tout le texte sans
    // sélection. Ne change rien si le résultat n'est pas Done.
    static Reindenter::Status reindent(QsciScintilla *editor, const QString &language);
    // editor:delete-line : supprime les lignes ; le curseur reste à la même colonne.
    static void deleteLines(QsciScintilla *editor);
    // editor:move-line-up / down : déplace les blocs d'une ligne, sélections comprises.
    // Rien ne bouge si un bloc touche déjà le haut (le bas) du document.
    static bool moveLines(QsciScintilla *editor, int direction);
    // editor:duplicate-lines : copie chaque bloc en dessous ; les sélections passent sur la copie.
    static void duplicateLines(QsciScintilla *editor);
    // editor:join-lines : joint la ligne à la suivante (ou les lignes du bloc), séparées
    // par une espace ; curseur au point de jonction.
    static void joinLines(QsciScintilla *editor);
    // editor:select-line : sélectionne les lignes entières ; répété, descend d'une ligne.
    static void selectLines(QsciScintilla *editor);
};
