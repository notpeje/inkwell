#pragma once

// Barre de recherche et de remplacement sous les éditeurs, comme le panneau
// find-and-replace de Pulsar : champ de recherche, champ de remplacement, options
// (casse, mot entier, regex), compteur « 3 sur 12 », occurrences surlignées.
//
// Dans les champs : entrée = suivant (remplacer dans le champ de remplacement),
// maj-entrée = précédent, alt-entrée = sélectionner toutes les occurrences,
// ctrl-entrée = tout remplacer. Échap passe par la commande de la fenêtre
// (editor:consolidate-selections), qui ferme d'abord la barre.
//
// Deux portées : le fichier courant (ctrl-f), ou un dossier (ctrl-shift-f, clic droit
// dans l'arborescence) avec un champ « dossier » ; là, entrée lance la recherche dans les
// fichiers (folderSearchRequested), que SearchController mène et affiche dans la page de
// résultats. La barre ne cherche jamais elle-même sur le disque.

#include "editor/TextSearch.h"
#include "editor/Theme.h"

#include <Qsci/qsciscintilla.h>

#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QWidget>

class QLabel;
class QLineEdit;
class QTimer;
class QToolButton;

class FindBar : public QWidget
{
    Q_OBJECT

public:
    enum class Scope { File, Folder };

    explicit FindBar(QWidget *parent = nullptr);

    // Éditeur où chercher (l'onglet courant) ; nullptr : aucun.
    void setEditor(QsciScintilla *editor);
    QsciScintilla *editor() const { return m_editor; }
    // Couleur des messages d'erreur (« Aucun résultat »).
    void setTheme(const Theme &theme);

    // find-and-replace:show : ouvre la barre, reprend la sélection (sur une ligne)
    // comme motif, met le curseur dans le champ de recherche.
    void showFind();
    // find-and-replace:show-replace : idem, curseur dans le champ de remplacement.
    void showReplace();
    // project-find:show : barre en portée dossier, champ « dossier » rempli avec dir.
    void showFindInFolder(const QString &dir);
    Scope scope() const { return m_scope; }
    QString folder() const;
    // Compteur en portée dossier (résumé donné par SearchController).
    void setFolderStatus(const QString &text);
    // Ferme la barre, efface les surlignages, rend la main à l'éditeur.
    void closeBar();

    // Occurrence suivante / précédente à partir de la sélection ; reprise à l'autre bout.
    bool findNext();
    bool findPrevious();
    // find-next-selected / find-previous-selected : la sélection (ou le mot sous le
    // curseur) devient le motif, puis recherche.
    bool findNextSelected();
    bool findPreviousSelected();
    // ctrl-e / ctrl-shift-e : la sélection devient le motif / le texte de remplacement.
    void useSelectionAsFindPattern();
    void useSelectionAsReplacePattern();
    // Remplace l'occurrence sélectionnée (s'il y en a une), puis passe à la suivante.
    bool replaceNext();
    // Remplace tout ; renvoie le nombre de remplacements.
    int replaceAll();
    // Toutes les occurrences deviennent des sélections (multi-curseur).
    int selectAllMatches();

    void toggleCaseSensitive();
    void toggleWholeWord();
    void toggleRegex();

    TextSearch::Options options() const;
    void setPattern(const QString &pattern);
    void setReplacement(const QString &text);
    QLineEdit *findField() const { return m_find; }
    QLineEdit *replaceField() const { return m_replace; }
    QLineEdit *folderField() const { return m_folderField; }
    // Texte du compteur (« 3 sur 12 », « Aucun résultat »…).
    QString statusText() const;
    // Occurrences surlignées dans l'éditeur (au plus HighlightLimit).
    QList<TextSearch::Match> highlightedMatches() const;

    static constexpr int CountLimit = 10000;       // au-delà : « 10000+ résultats »
    static constexpr int HighlightLimit = 2000;    // occurrences surlignées au plus

Q_SIGNALS:
    // Message pour la barre d'état (« Reprise au début », « 4 remplacements »).
    void message(const QString &text);
    // Portée dossier : entrée (chercher), ctrl-entrée ou « Tout remplacer ».
    void folderSearchRequested();
    void folderReplaceAllRequested();
    // Texte de remplacement saisi (aperçu des remplacements).
    void replacementEdited();
    // Motif, options ou occurrences recalculés, barre ouverte (aperçu à mettre à jour).
    void searchChanged();
    void closed();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QToolButton *makeButton(const QString &text, const QString &tip, bool checkable);
    void setScope(Scope scope);
    void open(QLineEdit *focusField);
    // Recalcule les occurrences, le surlignage et le compteur.
    void refresh();
    void clearHighlights();
    void updateStatus();
    // Recherche à chaque frappe dans le champ : depuis le début de la sélection.
    void onPatternEdited();
    bool find(bool forward, long from);
    void selectMatch(const TextSearch::Match &m);
    // Sélection principale, ou mot sous le curseur si takeWord.
    QString selectionOrWord(bool takeWord) const;
    TextSearch::Match wordAtCaret() const;
    bool findSelected(bool forward);
    QString escaped(const QString &text) const;

    QPointer<QsciScintilla> m_editor;
    QList<QMetaObject::Connection> m_editorConnections;
    QList<TextSearch::Match> m_matches;   // à jour après refresh() (au plus CountLimit)
    bool m_invalid = false;               // regex invalide
    Theme m_theme = Theme::dark();
    Scope m_scope = Scope::File;
    QString m_folderStatus;

    QLineEdit *m_find;   // enfants Qt de la barre
    QLineEdit *m_replace;
    QLineEdit *m_folderField;
    QLabel *m_status;
    QToolButton *m_caseButton;
    QToolButton *m_wordButton;
    QToolButton *m_regexButton;
    QTimer *m_refreshTimer;   // texte modifié pendant que la barre est ouverte
    QToolButton *m_searchButton;          // portée dossier seulement
    QList<QWidget *> m_fileOnlyButtons;   // portée fichier seulement
};
