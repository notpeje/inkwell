#pragma once

// Page de validation d'une réécriture par l'IA (cahier), à droite de la note : la note reste
// à gauche, la proposition s'affiche ici en lecture seule, avec la même police et les mêmes
// couleurs. Changements surlignés des deux côtés : lignes retirées ou changées en rouge dans
// la note, ajoutées ou changées en vert ici, et dans une ligne changée, les mots qui
// diffèrent. Les deux vues défilent ensemble.
//
// Clavier : ctrl-entrée accepte, échap refuse, n / p vont au changement suivant / précédent.
// La page ne décide de rien : elle demande (acceptRequested, rejectRequested).

#include "editor/Theme.h"
#include "git/LineDiff.h"

#include <QList>
#include <QPointer>
#include <QWidget>

class EditorTab;
class PanelHeader;
class QLabel;
class QPushButton;

class AiProposalView : public QWidget
{
    Q_OBJECT

public:
    // Marques posées dans les deux éditeurs (libres : 10 à 12 sont ceux de Git, les
    // indicateurs 12 à 19 ceux de la recherche, du linter et des liens).
    static constexpr int RemovedMarker = 20;
    static constexpr int AddedMarker = 21;
    static constexpr int WordIndicator = 20;

    // Mots changés dans une ligne : en caractères dans la ligne.
    struct Span
    {
        int line = 0;
        int start = 0;
        int length = 0;
        bool operator==(const Span &) const = default;
    };
    struct Marks
    {
        QList<LineDiff::Hunk> hunks;
        QList<int> removedLines;   // dans l'original
        QList<int> addedLines;     // dans la proposition
        QList<Span> removedWords;
        QList<Span> addedWords;
    };
    // Textes en \n.
    static Marks marks(const QString &original, const QString &proposal);
    // Ligne correspondante de l'autre texte : de l'original vers la proposition (fromOriginal),
    // ou l'inverse. Dans un bloc changé : même rang, borné au bloc.
    static int mapLine(const QList<LineDiff::Hunk> &hunks, int line, bool fromOriginal);

    explicit AiProposalView(QWidget *parent = nullptr);
    ~AiProposalView() override;

    void setTheme(const Theme &theme);

    // Requête partie : title (« Réécriture », « Rédaction »), origin (« modèle Contact »), attente.
    void showPending(const QString &title, const QString &origin);
    // note : éditeur de la note, marqué jusqu'à clear() ou jusqu'à ce qu'elle change.
    void showProposal(EditorTab *note, const QString &original, const QString &proposal);
    void showError(const QString &error);
    // Retire les marques de la note et oublie la proposition.
    void clear();

    // Changement suivant (step 1) ou précédent (-1), en boucle ; faux s'il n'y en a pas.
    bool goToChange(int step);
    void focusProposal();

    EditorTab *proposalEditor() const { return m_view; }
    QPushButton *acceptButton() const { return m_accept; }
    QString statusText() const;
    QString title() const;
    bool hasProposal() const { return m_note != nullptr; }

Q_SIGNALS:
    void acceptRequested();
    void rejectRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void markNote();
    void clearNote();
    void defineMarks(EditorTab *editor, int marker, const QColor &line, const QColor &word);
    // Fait suivre l'autre vue (synchronisation du défilement).
    void follow(bool fromNote);
    void setStatus(const QString &text);

    PanelHeader *m_header;   // enfants Qt
    QLabel *m_status;
    EditorTab *m_view;
    QPushButton *m_accept;
    QPushButton *m_reject;
    QPointer<EditorTab> m_note;
    QList<QMetaObject::Connection> m_noteConnections;
    Theme m_theme;
    Marks m_marks;
    bool m_following = false;
};
