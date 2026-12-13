#pragma once

// Multi-curseur d'un éditeur, sur les sélections multiples natives de Scintilla :
// ctrl-d (occurrence suivante), ctrl-shift-l / alt-f3 (toutes les occurrences),
// ctrl-k ctrl-d (passer l'occurrence), ctrl-u (annuler le dernier ajout),
// alt-shift-↑/↓ et ctrl-alt-↑/↓ (curseur sur la ligne voisine), échap (une seule
// sélection), et copier / couper / coller sur plusieurs sélections.
//
// Positions : octets du document (UTF-8), comme Scintilla.

#include <QList>
#include <QStringList>

class QsciScintilla;

class MultiCursor
{
public:
    // Une sélection : ancre et curseur (égaux pour un simple curseur).
    struct Range
    {
        long anchor = 0;
        long caret = 0;
        long start() const { return anchor < caret ? anchor : caret; }
        long end() const { return anchor < caret ? caret : anchor; }
        bool isEmpty() const { return anchor == caret; }
        bool operator==(const Range &) const = default;
    };

    explicit MultiCursor(QsciScintilla *editor);

    // Active la saisie et le collage sur toutes les sélections (à faire une fois par éditeur).
    static void enable(QsciScintilla *editor);
    // Sélections dans l'ordre de Scintilla (la 0 est la plus ancienne).
    static QList<Range> ranges(const QsciScintilla *editor);
    static int mainIndex(const QsciScintilla *editor);
    // Remplace toutes les sélections ; main : indice de la sélection principale.
    static void setRanges(QsciScintilla *editor, const QList<Range> &ranges, int main);

    // find-and-replace:select-next : sans sélection, sélectionne le mot (mot entier
    // ensuite) ; sinon ajoute l'occurrence suivante.
    void selectNext();
    // find-and-replace:select-all : toutes les occurrences de la sélection.
    void selectAll();
    // find-and-replace:select-skip : remplace la sélection principale par l'occurrence suivante.
    void skipNext();
    // find-and-replace:select-undo : retire la dernière sélection ajoutée.
    void undoSelection();
    // editor:add-selection-above / below : curseur sur la ligne voisine, même colonne ;
    // une ligne trop courte est sautée (comme Pulsar).
    void addSelectionAbove() { addVertical(-1); }
    void addSelectionBelow() { addVertical(1); }
    // editor:consolidate-selections : ne garde que la première sélection.
    void consolidate();
    // ctrl-clic : ajoute un curseur à cette position, ou retire celui qui y est déjà.
    void toggleCaretAt(long position);

    // Plusieurs sélections : copie leurs textes, une ligne chacun ; collage d'autant de
    // lignes que de sélections : une ligne par sélection. Sinon, comportement normal.
    void copy();
    void cut();
    void paste();

private:
    void addVertical(int direction);
    // Drapeaux de recherche ; true si la sélection principale est vide (Scintilla
    // sélectionnera d'abord le mot sous le curseur).
    bool prepareSearch();
    void rememberExpanded(bool wasEmpty);
    // Remplace chaque sélection (triées par position) par le texte correspondant ;
    // un curseur après chaque texte inséré. Une seule action d'annulation.
    void replaceEach(const QList<Range> &sorted, const QStringList &texts);
    void pushAdded(int countBefore);

    QsciScintilla *m_editor;   // non propriétaire : l'éditeur possède ce MultiCursor
    QList<Range> m_added;      // sélections ajoutées, pour ctrl-u
    bool m_wholeWord = false;  // recherche ctrl-d partie d'un mot sous le curseur
    Range m_expanded{-1, -1};  // mot sélectionné à partir d'un simple curseur
};
