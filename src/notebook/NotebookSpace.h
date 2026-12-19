#pragma once

// Le cahier : second espace de la fenêtre, étanche au projet. Il assemble les mêmes briques
// que le mode code (onglets, arborescence, recherche, ctrl-p, aperçu) sur son propre dossier,
// sans terminal, Git ni analyse du code ; l'IA n'y sert qu'à réécrire une note, avec
// validation. Créé à la première bascule (MainWindow).
//
// Tout son état (onglets ouverts, copies de secours) est dans <cahier>/.inkwell, jamais dans
// l'état d'Inkwell : les notes ne laissent rien hors de leur dossier.

#include "app/SessionStore.h"
#include "config/AiSettings.h"
#include "config/EditorSettings.h"
#include "editor/Theme.h"
#include "notebook/NoteIndex.h"
#include "notebook/NoteTemplates.h"

#include <QPointer>
#include <QWidget>

#include <functional>
#include <optional>

class AiClient;
class AiNoteWriter;
class AiProposalView;
class BacklinkFinder;
class BackupStore;
class DiskChangeBar;
class EditorTab;
class EditorTabs;
class FileActions;
class FileFinder;
class FileSyncController;
class FileTree;
class FindBar;
class MarkdownView;
class MenuButton;
class NoteSaver;
class NoteTableView;
class NoticeBar;
class ProjectIndex;
class QMenu;
class QSplitter;
class QTimer;
class SearchController;
class SearchResultsView;
class SnippetLibrary;

class NotebookSpace : public QWidget
{
    Q_OBJECT

public:
    // dir : dossier existant ; menu : menu de la fenêtre (non propriétaire).
    NotebookSpace(const QString &dir, QMenu *menu, QWidget *parent = nullptr);
    ~NotebookSpace() override;

    QString dir() const { return m_dir; }
    // Dossier d'état, dans le cahier.
    static QString stateDir(const QString &dir);
    // Ce qui n'est ni fichier ni dossier dans l'état d'un cahier (reçu d'ailleurs ?) : écrire
    // dans un lien toucherait un fichier extérieur, lire un tube nommé bloquerait. Son chemin, ou vide.
    static QString intruderInState(const QString &dir);

    // Rouvre les notes de la dernière fois, puis propose les textes retrouvés.
    void restore();
    // Enregistre notes et onglets ouverts ; faux s'il reste une note en conflit.
    bool saveAll();
    // Avant de disparaître : enregistre, et demande quoi faire des conflits. Faux : annulé.
    bool prepareClose();

    // Le cahier a été repris par une autre fenêtre : garde les textes non enregistrés dans
    // les copies de secours, sans toucher aux notes. À détruire ensuite.
    void abandon();
    // Faux : le cahier n'est plus à cette fenêtre, ne plus rien y écrire (NotebookClaim).
    void setGuard(std::function<bool()> guard);

    void applySettings(const EditorSettings &settings, const Theme &theme);
    void setReservedKeys(const QList<QKeySequence> &keys);
    void setSnippetLibrary(const SnippetLibrary *library);

    // Commandes de la fenêtre, quand le cahier est affiché.
    // Nom et modèle d'une note à créer ; nom vide : annulé.
    struct NewNote
    {
        QString name;
        QString templateName;   // vide : note vide
    };
    using NoteAsker = std::function<NewNote(const QStringList &templates)>;
    void setNoteAsker(NoteAsker asker) { m_askNote = std::move(asker); }
    // dir vide : dossier demandé par le modèle, sinon racine du cahier.
    void newNote(const QString &dir = {});
    void newDrawing();
    // La liste de tâches du cahier, une seule, à sa racine : toujours présente (refaite à
    // l'ouverture du cahier si elle manque) ; ctrl-alt-k l'ouvre.
    void openTodo();
    QString todoPath() const;
    // Crée la liste vide si elle n'existe pas ; faux (message émis) si impossible.
    bool ensureTodo();
    // Crée un dessin à côté de la note courante et y insère son lien.
    void insertDrawing();
    // Suit le lien sous le curseur ; une note absente est créée.
    void followLinkAtCaret();
    void toggleBacklinks();
    // Tableau des fiches, à la place des notes ; du type de la note courante si elle en a un.
    void toggleTable();
    void closeTable();
    bool isTableShown() const;
    // ctrl-f dans le tableau ou la liste de tâches : son filtre ; faux s'il n'y en a pas d'affiché.
    bool focusTableFilter();
    // Commande d'édition appliquée au dessin, à la liste de tâches ou au tableau affiché ; faux s'il n'y en a pas, ou si elle
    // n'y a pas de sens.
    bool runDrawingCommand(const QString &id);
    // Éditeur affiché, sauf si un dessin, une liste de tâches ou le tableau le couvre.
    EditorTab *textEditor() const;
    // Réécrit la note affichée par l'IA (client non propriétaire) : proposition à droite, à
    // la place de l'aperçu, remplaçant la note seulement si elle est acceptée. Draft : rédige
    // la fiche d'après le texte collé ; modèle d'après « type: », sinon d'après le dossier.
    void rewriteWithAi(AiClient *client, const AiSettings &settings, bool draft = false);
    // Page de la réécriture ouverte (attente, proposition ou erreur).
    bool isRewriting() const;
    void toggleTree();
    void toggleFinder(bool openNotesOnly);
    void findInNotebook();
    void focusEditor();
    MenuButton *menuButton() const;

    EditorTabs *tabs() const { return m_tabs; }
    FindBar *findBar() const { return m_findBar; }
    SearchController *search() const { return m_search; }
    FileTree *fileTree() const { return m_fileTree; }
    FileActions *fileActions() const { return m_fileActions; }
    FileSyncController *fileSync() const { return m_fileSync; }
    NoteSaver *saver() const { return m_saver; }
    NoticeBar *recoveryBar() const { return m_recoveryBar; }
    // nullptr tant qu'ils n'ont pas servi.
    FileFinder *finder() const;
    BacklinkFinder *backlinkFinder() const;
    NoteIndex *noteIndex() const { return m_notes; }
    MarkdownView *markdownView() const { return m_markdown; }
    NoteTableView *table() const { return m_table; }
    AiProposalView *proposalView() const { return m_proposal; }
    AiNoteWriter *noteWriter() const { return m_writer; }

Q_SIGNALS:
    void currentEditorChanged(EditorTab *editor);
    void message(const QString &text);
    void errorOccurred(const QString &title, const QString &message);
    // Page de la réécriture ouverte ou fermée.
    void rewritingChanged();

private:
    void buildLayout(QMenu *menu);
    void showEditor(EditorTab *editor);
    // Pose ou retire la page de dessin, selon le nom du fichier.
    void updateDrawing(EditorTab *editor);
    // Pose ou retire la page de tâches, selon le nom du fichier.
    void updateTodo(EditorTab *editor);
    void followLink(EditorTab *editor, const WikiLinks::Link &link);
    // Fichier ou dossier renommé : les liens qui y menaient suivent.
    void updateLinks(const QString &from, const QString &to);
    bool rewriteLinks(const NoteIndex::Change &change);
    // Réécrit une note, dans son onglet si elle est ouverte. change : nouveau texte, ou rien
    // pour renoncer.
    bool rewriteNote(const QString &file, const std::function<std::optional<QString>(const QString &)> &change);
    bool setProperty(const QString &file, const QString &key, const QString &value);
    void connectParts();
    void setTreeVisible(bool visible);
    void saveSession();
    // Aperçu à droite, ouvert pour toute note Markdown (jamais pour un dessin) ; il ne
    // se ferme pas.
    void showMarkdown();
    void closeMarkdown();
    void sizeSidePage(QWidget *page);
    AiProposalView *ensureProposal();
    // Ferme la page de la réécriture ; accepted : proposition acceptée, sinon refusée.
    void closeProposal(bool accepted);

    QString m_dir;
    QSplitter *m_splitter;         // enfants Qt
    QWidget *m_treePanel;
    FileTree *m_fileTree;
    QWidget *m_editorArea;
    QSplitter *m_editorSplitter;
    EditorTabs *m_tabs;
    SearchResultsView *m_results;
    FindBar *m_findBar;
    SearchController *m_search;
    DiskChangeBar *m_diskBar;
    FileSyncController *m_fileSync;
    NoticeBar *m_recoveryBar;
    NoteSaver *m_saver;
    BackupStore *m_backups;
    ProjectIndex *m_index;         // ctrl-p
    NoteIndex *m_notes;            // liens, tags, propriétés
    FileActions *m_fileActions;
    QTimer *m_sessionTimer;
    MenuButton *m_treeMenuButton = nullptr;
    MenuButton *m_tabsMenuButton = nullptr;
    QPointer<FileFinder> m_finder;   // enfant de la fenêtre, par-dessus tout
    QPointer<BacklinkFinder> m_backlinks;   // idem
    MarkdownView *m_markdown = nullptr;
    bool m_previewSized = false;
    NoteTableView *m_table = nullptr;       // à la demande
    AiProposalView *m_proposal = nullptr;   // idem
    AiNoteWriter *m_writer = nullptr;       // idem
    QString m_preferredTemplate;            // proposé par « Nouvelle fiche »
    SessionStore m_sessions;
    NoteTemplates m_templates;
    NoteAsker m_askNote;
    bool m_sessionActive = false;
    std::function<bool()> m_guard;
    Theme m_theme;
};
