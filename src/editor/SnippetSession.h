#pragma once

// Snippet déployé dans un éditeur, comme le paquet snippets de Pulsar : Tab / shift-Tab
// passent d'un champ à l'autre ($1, $2…, puis $0 ou la fin du snippet), les champs de
// même numéro sont sélectionnés ensemble (miroirs, sélections multiples de Scintilla).
// La session se termine au dernier champ, sur échap, sur annuler / rétablir, ou quand le
// curseur sort du snippet.
//
// Les positions des champs suivent les modifications du texte (notification SCN_MODIFIED
// transmise par l'éditeur), y compris les champs vides, qu'un indicateur ne saurait marquer.
// Positions : octets du document (UTF-8), comme Scintilla.

#include <QList>
#include <QString>

class QsciScintilla;

class SnippetSession
{
public:
    // Champ suivi dans le document.
    struct Stop
    {
        int index = 0;
        long start = 0;
        long end = 0;
        bool dead = false;   // effacé avec le champ qui le contenait : sauté
        int parent = -1;     // indice dans stops() du champ qui le contient, -1 si aucun
    };

    explicit SnippetSession(QsciScintilla *editor);

    // Remplace [from, to) par le snippet (une seule action d'annulation), avec
    // l'indentation de la ligne, la fin de ligne et les tabulations de l'éditeur, puis
    // sélectionne le premier champ. Sans champ numéroté, le curseur va à $0 ou à la fin.
    void insert(const QString &body, long from, long to);

    bool isActive() const { return m_active; }
    // Champ suivant / précédent ; false si la session n'est pas active.
    bool nextField();
    bool previousField();
    void end();

    // Notifications de l'éditeur.
    void textInserted(long position, long length);
    void textDeleted(long position, long length);
    void caretMoved();

    // Pour les tests : champs suivis et numéro du champ courant (-1 si inactif).
    const QList<Stop> &stops() const { return m_stops; }
    int currentIndex() const;

private:
    // Sélectionne le champ m_order[pos] (true), ou finit la session à $0 / à la fin.
    bool select(int pos);
    bool isAlive(int index) const;
    // stop contient-il (à n'importe quel niveau) le champ d'indice inner ?
    bool isAncestor(int stop, int inner) const;

    QsciScintilla *m_editor;   // non propriétaire : l'éditeur possède cette session
    QList<Stop> m_stops;
    QList<int> m_order;        // numéros dans l'ordre de Tab : 1, 2…, puis 0 s'il existe
    int m_pos = -1;            // indice dans m_order
    long m_start = 0;          // étendue du snippet
    long m_end = 0;
    bool m_active = false;
    bool m_selecting = false;  // pendant nos propres changements de sélection
};
