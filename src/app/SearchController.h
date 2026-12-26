#pragma once

// Relie la barre de recherche, la page de résultats, les onglets et FileSearch.
//
// - Portée fichier (ctrl-f) : dès qu'un remplacement est saisi, la page s'ouvre avec
//   l'aperçu des remplacements du fichier courant, recalculé à chaque changement
//   (motif, options, texte) ; « Tout remplacer » de la page = celui de la barre.
// - Portée dossier (ctrl-shift-f, clic droit dans l'arborescence) : entrée lance
//   FileSearch ; les fichiers arrivent dans la page au fil de la recherche. Tout
//   remplacer (après confirmation) modifie les fichiers ouverts dans leur éditeur
//   (annulable) et les autres sur le disque, puis relance la recherche.
// - Un clic sur une occurrence l'ouvre et la sélectionne.

#include "editor/SearchPattern.h"
#include "project/FileSearch.h"

#include <Qsci/qsciscintilla.h>

#include <QObject>
#include <QPointer>

#include <functional>

class EditorTab;
class EditorColumns;
class FindBar;
class SearchResultsView;

class SearchController : public QObject
{
    Q_OBJECT

public:
    enum class Mode { None, File, Folder };
    // Confirmation avant de remplacer dans les fichiers ; remplaçable pour les tests.
    using ReplaceConfirm = std::function<bool(int hits, int files)>;

    SearchController(FindBar *bar, SearchResultsView *view, EditorColumns *columns, QObject *parent = nullptr);

    // Fins de nom où ne pas chercher ni remplacer (dessins du cahier).
    void setSkippedSuffixes(const QStringList &suffixes) { m_skippedSuffixes = suffixes; }
    // Ouvre la barre en portée dossier sur dir.
    void searchInFolder(const QString &dir);
    // Lance la recherche dans le dossier de la barre ; false si rien n'a pu être lancé
    // (dossier introuvable, motif vide ou invalide : la barre l'affiche).
    bool runFolderSearch();
    // Aperçu du fichier courant dans la page.
    void showFilePreview();
    // « Tout remplacer » de la page : selon ce qu'elle montre (fichier ou dossier).
    void replaceAllFromResults();
    // Tout remplacer dans le dossier de la barre (bouton, ctrl-entrée en portée dossier).
    // Si la recherche n'a pas été faite, est en cours ou ne correspond plus à la barre
    // (motif, options, dossier), elle est relancée et le remplacement suit.
    void replaceInFolder();
    // Va à l'occurrence (indices de la page).
    void activateHit(int file, int hit);
    void closeResults();

    Mode mode() const { return m_mode; }
    FileSearch *fileSearch() const { return m_search; }
    void setReplaceConfirm(ReplaceConfirm confirm) { m_confirm = std::move(confirm); }

    // Remplace les occurrences du motif dans un éditeur, en une annulation.
    static int replaceInEditor(QsciScintilla *editor, const SearchPattern &pattern, const QString &replacement);
    // Position Scintilla (octets) d'une colonne UTF-16 dans une ligne.
    static long positionOf(QsciScintilla *editor, int line, const QString &lineText, qsizetype column);

Q_SIGNALS:
    void message(const QString &text);
    void errorOccurred(const QString &title, const QString &message);
    // La page vient d'apparaître (la fenêtre lui donne sa place).
    void resultsShown();
    void resultsClosed();

private:
    void onReplacementEdited();
    void onSearchChanged();
    void onFileFound(const FileHits &hits);
    void onFinished(const FileSearch::Summary &summary);
    void updateReplacementPreview();
    void showResults();
    void selectRange(QsciScintilla *editor, long start, long end);
    bool defaultConfirm(int hits, int files);
    void replaceListedFiles();
    void report(const QString &text);
    static QString countText(int hits, int files);

    FindBar *m_bar;              // non propriétaire (enfants de la fenêtre)
    SearchResultsView *m_view;
    EditorColumns *m_columns;
    FileSearch *m_search;        // enfant Qt
    Mode m_mode = Mode::None;
    QString m_folderTitle;       // nom du dossier de la dernière recherche
    QStringList m_skippedSuffixes;
    QString m_searchedFolder;    // dernière recherche : dossier (absolu) et options
    TextSearch::Options m_searchedOptions;
    bool m_replaceAfterSearch = false;   // tout remplacer demandé avant la fin de la recherche
    QString m_replacedText;      // « Remplacé : … », montré avec le résultat de la relance
    QPointer<QsciScintilla> m_previewEditor;
    ReplaceConfirm m_confirm;
};
