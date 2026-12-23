#pragma once

// Fenêtre principale : arborescence du projet à gauche, onglets d'édition à droite. Second
// espace, le cahier (NotebookSpace), affiché à la place par notebook:toggle.

#include "editor/AppColor.h"
#include "notebook/NotebookClaim.h"

#include <QMainWindow>
#include <QStringList>

#include <functional>
#include <memory>
#include <utility>

class AiClient;
class AiCommenter;
class AiIndicator;
class AiResultView;
class AiReviewer;
class AppBar;
class AppSpace;
class CommandPalette;
class CommandRegistry;
class Config;
class EditorTab;
class EditorTabs;
class DiskChangeBar;
class FileActions;
class FileFinder;
class GoToLine;
class SymbolSelector;
class LanguageSelector;
class FileSyncController;
class FileTree;
class FileWatcher;
class FindBar;
class EditorStatus;
class BackupStore;
class BranchSelector;
class GitBranchIndicator;
class GitChangesView;
class GitGraphView;
class GitGutter;
class MarkdownView;
class MemoryTrimmer;
class MenuButton;
class NotebookLocator;
class NotebookSpace;
class NotebookTransfer;
class NoticeBar;
class QLabel;
class QMenu;
class GitRepository;
class SearchController;
class SearchResultsView;
class KeymapManager;
class LintController;
class LintIndicator;
class ProjectIndex;
class QSplitter;
class QStackedWidget;
class QTimer;
class SessionStore;
class SnippetLibrary;
class TerminalPanel;
class ThemeIndicator;
class AppColorIndicator;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    // config : chemin de config.json (vide : Config::defaultPath()).
    explicit MainWindow(const QString &configPath = {}, QWidget *parent = nullptr);
    ~MainWindow() override;

    // Ouvre un dossier comme projet (racine de l'arborescence).
    void openProject(const QString &dir);
    // Ouvre un fichier dans un onglet ; un fichier absent donne un onglet vide.
    void openFile(const QString &path);
    // Idem, curseur à cette ligne et cette colonne (depuis 1 ; ligne 0 : sans déplacer).
    void openFileAt(const QString &path, const std::pair<int, int> &position);

    // Lancement sans fichier : ouvre dir (vide : le dernier projet) et rouvre ses onglets,
    // si editor.restoreSession. La session de ce projet est ensuite tenue à jour.
    void restoreSession(const QString &dir);
    // Propose, dans un bandeau, les textes non enregistrés laissés par une fenêtre morte.
    void offerRecovery();

    QString projectDir() const { return m_projectDir; }
    BackupStore *backups() const { return m_backups; }
    GitChangesView *gitChanges() const { return m_gitChanges; }   // nullptr avant le premier usage
    LintController *linter() const { return m_linter; }
    MemoryTrimmer *memoryTrimmer() const { return m_trimmer; }
    LintIndicator *lintIndicator() const { return m_lintIndicator; }
    NoticeBar *recoveryBar() const { return m_recoveryBar; }
    EditorTabs *editorTabs() const { return m_tabs; }
    Config *config() const { return m_config; }
    CommandRegistry *commands() const { return m_commands; }
    KeymapManager *keymap() const { return m_keymap; }
    FindBar *findBar() const { return m_findBar; }
    SearchResultsView *searchResults() const { return m_results; }
    SearchController *search() const { return m_search; }
    DiskChangeBar *diskChangeBar() const { return m_diskBar; }
    FileSyncController *fileSync() const { return m_fileSync; }
    FileTree *fileTree() const { return m_fileTree; }
    ProjectIndex *projectIndex() const { return m_index; }
    // Popups de recherche floue : nullptr tant qu'elles n'ont pas servi.
    FileFinder *fileFinder() const { return m_fileFinder; }
    CommandPalette *commandPalette() const { return m_palette; }
    LanguageSelector *languageSelector() const { return m_languageSelector; }
    SymbolSelector *symbolSelector() const { return m_symbolSelector; }
    GoToLine *goToLine() const { return m_goToLine; }
    FileActions *fileActions() const { return m_fileActions; }
    BranchSelector *branchSelector() const { return m_branchSelector; }
    // Terminal : nullptr tant que ctrl-` n'a pas servi.
    TerminalPanel *terminalPanel() const { return m_terminal; }
    // Barre d'état : éditeur courant, branche Git (dépôt : nullptr tant qu'aucun dossier
    // n'est ouvert).
    EditorStatus *editorStatus() const { return m_editorStatus; }
    GitBranchIndicator *gitIndicator() const { return m_gitIndicator; }
    // IA : client partagé, état dans la barre d'état ; « commenter » créé au premier usage.
    AiClient *aiClient() const { return m_ai; }
    AiIndicator *aiIndicator() const { return m_aiIndicator; }
    AiCommenter *aiCommenter() const { return m_aiCommenter; }
    AiReviewer *aiReviewer() const { return m_aiReviewer; }
    // Page de réponse de l'IA (expliquer, vérifier) : nullptr tant qu'elle n'a pas servi.
    AiResultView *aiResultView() const { return m_aiResult; }
    // Aperçu Markdown : nullptr tant que markdown-preview:toggle n'a pas servi.
    MarkdownView *markdownView() const { return m_markdown; }
    GitRepository *gitRepository() const { return m_git; }
    // Graphe Git : nullptr tant que git:graph n'a pas servi.
    GitGraphView *gitGraph() const { return m_gitGraph; }
    // Snippets fournis et snippets.json de l'utilisateur (à côté de config.json).
    SnippetLibrary *snippets() const { return m_snippets.get(); }

    // Barre des applis ; transferts et mail : nullptr avant leur premier affichage.
    AppBar *appBar() const { return m_appBar; }
    AppSpace *transferSpace() const { return m_transferSpace; }
    AppSpace *mailSpace() const { return m_mailSpace; }
    // Appli affichée ; nullptr dans le code et le cahier.
    AppSpace *activeApp() const;
    bool inCode() const;

    // Mode cahier : nullptr avant la première bascule.
    NotebookSpace *notebook() const { return m_notebook; }
    bool inNotebook() const;
    NotebookLocator *notebookLocator() const { return m_notebookLocator.get(); }
    NotebookTransfer *notebookTransfer() const { return m_transfer; }
    // Cahier exporté (.tar.gpg) à mettre à la place du cahier, après questions.
    void importNotebook(const QString &file);
    // « Ce dossier est celui du cahier » : proposé quand on l'ouvre comme projet.
    NoticeBar *notebookBar() const { return m_notebookBar; }

    // Menus de la fenêtre : titre, puis identifiants de commande (« - » : séparateur).
    static const QList<std::pair<QString, QStringList>> &menuLayout();
    // Menu du bouton ☰ : un sous-menu par titre de menuLayout.
    QMenu *mainMenu() const { return m_mainMenu.get(); }
    // Bouton ☰ visible : en haut de l'arbre ou, arbre caché, à gauche des onglets.
    MenuButton *menuButton() const;

protected:
    void closeEvent(QCloseEvent *event) override;
    // Fond derrière les panneaux (RoundedPanel).
    void paintEvent(QPaintEvent *event) override;
    // Fenêtre réactivée : l'état Git a pu changer ailleurs.
    void changeEvent(QEvent *event) override;
    // Alt pressé puis relâché seul : ouvre le menu.
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    // Éléments de l'espace affiché (code ou cahier), pour les commandes.
    EditorTabs *activeTabs() const;
    FindBar *activeFindBar() const;
    // Éditeur courant de l'espace affiché ; nullptr si un dessin le couvre.
    EditorTab *textEditor() const;
    bool runDrawingCommand(const QString &id);
    SearchController *activeSearch() const;
    void newFile();
    // notebook:toggle : passe du code au cahier, créé (et son dossier demandé) au premier usage.
    void toggleNotebook();
    // Trouve le dossier et demande le cahier ; l'affiche tout de suite, ou quand la fenêtre
    // qui le tient l'a rendu.
    void openNotebook();
    void createNotebook();
    void dropNotebook();
    // Une autre fenêtre demande le cahier : enregistré et fermé, ou gardé (faux).
    bool yieldNotebook();
    // Une autre fenêtre l'a repris d'office (celle-ci ne répondait plus).
    void loseNotebook();
    void notebookRefused(NotebookClaim::Refusal reason);
    // Dossier du verrou entre fenêtres, dans le cahier.
    QString notebookLockDir() const;
    // Écritures permises : cahier tenu.
    bool canWriteNotebook();
    void exportNotebook();
    void importNotebook();
    // Dossier retenu à l'instant dans config.json : relu une seule fois.
    void reloadNotebookPath();
    void applyNotebookSettings();
    void showSpace(QWidget *space);
    // Thème de l'espace affiché : chacun a le sien.
    Theme spaceTheme() const;
    // Appli affichée dont la couleur se règle ; sans objet dans le code.
    AppColor::App colorApp() const;
    void showCode();
    // Affiche une appli, créée au besoin.
    void showTransfers();
    void showMail();
    void showApp(AppSpace *app);
    // Branche une appli tout juste créée sur la fenêtre.
    void addApp(AppSpace *app);
    // Ouvre config.json à la section demandée par une appli.
    void openSettings(const QString &section);
    // Commandes grisées : celles du code dans le cahier, l'IA pendant une requête.
    void updateCommandStates();
    void connectNotebook();
    void offerNotebook(const QString &dir);

    // Durée d'un message dans la barre d'état (ms).
    enum class MessageTime { Short = 3000, Normal = 5000, Long = 10000 };

    // Toutes les commandes de la fenêtre, dans le registre, par menu.
    void registerCommands();
    void registerFileCommands();
    void registerEditCommands();
    void registerSelectionCommands();
    void registerFindCommands();
    void registerViewCommands();
    void registerAiCommands();
    // ai:comment-selection : sélection de l'éditeur courant commentée par l'IA.
    void commentSelectionWithAi();
    // ai:explain-selection, ai:check-selection : réponse dans la page de droite.
    void reviewSelectionWithAi(int task);
    AiResultView *ensureAiResult();
    void closeAiResult();
    // false (et message) si la section ai de config.json est incomplète.
    bool checkAiConfigured();
    // Commande qui agit sur l'éditeur courant (sans effet s'il n'y en a pas).
    void addEditorCommand(const QString &id, const QString &title, std::function<void(EditorTab *)> fn);
    // Barre de menus construite depuis le registre et menuLayout().
    void buildMenus();
    // Lance fn sur l'éditeur courant, s'il y en a un.
    void withEditor(const std::function<void(EditorTab *)> &fn);
    // Dossier de travail : le projet, sinon le dossier du fichier courant (vide : aucun).
    QString currentFolder() const;
    // Message passager dans la barre d'état.
    void flash(const QString &text, MessageTime time = MessageTime::Normal);
    void toggleFileTree();
    void chooseProject();
    void chooseFile();
    // ctrl-shift-f : le projet, sinon le dossier du fichier courant.
    void findInProject();
    // ctrl-p / ctrl-b : popup créée au premier usage ; index sur le projet, sinon le
    // dossier du fichier courant.
    void showFileFinder(bool openFilesOnly);
    void toggleCommandPalette();
    // ctrl-shift-l : langage de l'onglet courant.
    void toggleLanguageSelector();
    // ctrl-r : fonctions et classes du fichier ; ctrl-g : ligne.
    void toggleSymbols();
    void toggleGoToLine();
    // Demandes de l'arborescence (clic droit, f2, suppr).
    void connectFileActions();
    // Clic sur la branche ou git:switch-branch : changer de branche du dépôt.
    void toggleBranchSelector();
    // Une seule popup à la fois : ferme les autres (le focus revient d'abord à l'éditeur).
    void dismissPopupsExcept(const QWidget *keep);
    // terminal:toggle : montre le terminal et lui donne le focus ; s'il est visible, le
    // cache (focus rendu à l'éditeur s'il était dans le terminal).
    void toggleTerminal();
    // terminal:focus : passe le focus de l'éditeur au terminal (montré au besoin) et retour.
    void toggleTerminalFocus();
    void showTerminal();
    // script:run : enregistre le script de l'onglet courant s'il le faut, puis l'exécute
    // dans le terminal, depuis son dossier.
    void runScript();
    void focusEditor();
    // Terminal créé au premier usage, page à droite des éditeurs.
    TerminalPanel *ensureTerminal();
    void applyTerminalSettings();
    // Menu des thèmes : choix écrit dans config.json, appliqué aussitôt.
    void chooseTheme(const QString &id);
    // Appli affichée, dans la barre d'état ; cachée dans le code.
    void updateColorIndicator();
    // Couleur d'une appli : sélecteur libre, puis même chemin que chooseTheme.
    void pickAppColor(AppColor::App app);
    void chooseAppColor(AppColor::App app, const QString &value);
    // Relit config.json, que la fenêtre vient d'écrire.
    void reloadWrittenConfig();
    // git:graph : montre le graphe du dépôt à droite des éditeurs (à la place des
    // résultats de recherche) ; s'il est visible, le cache.
    // Page des changements, créée au premier usage.
    GitChangesView *ensureGitChanges();
    void toggleGitChanges();
    void closeGitChanges();
    void revertHunk();
    // markdown-preview:toggle : aperçu de l'onglet Markdown courant, à droite des éditeurs.
    MarkdownView *ensureMarkdown();
    void toggleMarkdown();
    void closeMarkdown();
    // Aperçu visible : suit l'onglet Markdown courant, se ferme avec son onglet.
    void followMarkdown(EditorTab *current);
    void toggleGitGraph();
    void closeGitGraph();
    GitGraphView *ensureGitGraph();
    // Une seule page à droite (résultats, Git, IA, aperçu, terminal) : cache toutes les autres. Le
    // focus revient à l'éditeur s'il était dans l'une d'elles.
    void hideSidePages(const QWidget *keep);
    // Dépôt changé : graphe visible relu (ou fermé si le dossier n'est plus un dépôt).
    void onGitChanged();
    // Ligne « Modifications en cours » du graphe, d'après l'état lu par GitRepository.
    void updateWorkingChanges();
    // Page de droite : pageWidth, ou deux cinquièmes de la largeur (0).
    void sizeSidePage(QWidget *page, int pageWidth = 0);
    void showError(const QString &title, const QString &message);
    void updateTitle();
    // linter:next-problem, linter:previous-problem : curseur et message.
    void goToProblem(int step);
    void saveSession();
    void openSessionFiles();
    // Crée config.json s'il manque, puis le relit (démarrage, enregistrement du fichier).
    void reloadConfig();
    // Thème et réglages de config.json appliqués à l'application et aux éditeurs.
    void applyConfig();
    void onFileSaved(const QString &path);
    // config.json ou snippets.json modifié hors d'Inkwell (autre éditeur, script…).
    void onSettingsFileChanged(const QString &path);
    // Relit snippets.json (démarrage, enregistrement du fichier) ; erreur dans la barre d'état.
    void reloadSnippets();
    // application:open-your-snippets : crée snippets.json s'il manque, puis l'ouvre.
    void openUserSnippets();

    Config *m_config;   // enfants Qt de la fenêtre
    CommandRegistry *m_commands;
    KeymapManager *m_keymap;
    QStringList m_keymapWarnings;   // dernier KeymapManager::apply
    AppBar *m_appBar;
    QStackedWidget *m_spaces;       // code | cahier | applis
    AppSpace *m_transferSpace = nullptr;   // créés au premier affichage
    AppSpace *m_mailSpace = nullptr;
    QSplitter *m_splitter;          // espace du code
    void setTreeVisible(bool visible);

    std::unique_ptr<QMenu> m_mainMenu;
    MenuButton *m_treeMenuButton;
    MenuButton *m_tabsMenuButton;
    QLabel *m_projectName;
    bool m_altAlone = false;
    QWidget *m_treePanel;   // panneau de gauche : l'arbre et ses marges
    FileTree *m_fileTree;
    QWidget *m_editorArea;        // éditeurs et résultats, barre de recherche dessous
    QSplitter *m_editorSplitter;  // onglets | pages de droite (une visible au plus)
    EditorTabs *m_tabs;
    SearchResultsView *m_results;
    FindBar *m_findBar;
    SearchController *m_search;
    DiskChangeBar *m_diskBar;           // fichier courant changé ou supprimé sur le disque
    FileSyncController *m_fileSync;
    NoticeBar *m_recoveryBar;           // textes non enregistrés retrouvés
    NoticeBar *m_notebookBar;           // dossier ouvert = le cahier
    BackupStore *m_backups;
    std::unique_ptr<SessionStore> m_sessions;
    QTimer *m_sessionTimer;
    bool m_sessionActive = false;       // faux : lancé avec des fichiers, rien n'est retenu
    ProjectIndex *m_index;              // parcouru au premier ctrl-p seulement
    FileFinder *m_fileFinder = nullptr; // créées à la demande
    CommandPalette *m_palette = nullptr;
    LanguageSelector *m_languageSelector = nullptr;
    SymbolSelector *m_symbolSelector = nullptr;
    GoToLine *m_goToLine = nullptr;
    FileActions *m_fileActions;
    BranchSelector *m_branchSelector = nullptr;
    TerminalPanel *m_terminal = nullptr;   // créé au premier ctrl-`
    EditorStatus *m_editorStatus;
    MemoryTrimmer *m_trimmer;           // mémoire des onglets fermés rendue au système
    LintController *m_linter;
    GitGutter *m_gitGutter;
    QTimer *m_gitPulse;                 // relecture de l'état Git pendant une sortie du terminal
    GitChangesView *m_gitChanges = nullptr;
    QWidget *m_codeStatus;              // éléments de la barre d'état propres au code
    LintIndicator *m_lintIndicator;
    GitBranchIndicator *m_gitIndicator;
    ThemeIndicator *m_themeIndicator;
    AppColorIndicator *m_colorIndicator;   // sa place dans le cahier et les applis
    AiClient *m_ai;
    AiIndicator *m_aiIndicator;
    AiCommenter *m_aiCommenter = nullptr;   // créés au premier usage
    AiReviewer *m_aiReviewer = nullptr;
    AiResultView *m_aiResult = nullptr;
    MarkdownView *m_markdown = nullptr;
    GitRepository *m_git = nullptr;        // créé à l'ouverture d'un dossier
    GitGraphView *m_gitGraph = nullptr;    // créé au premier git:graph
    QString m_projectDir;
    std::unique_ptr<SnippetLibrary> m_snippets;
    FileWatcher *m_settingsWatcher;   // config.json et snippets.json, relus s'ils changent
    std::unique_ptr<NotebookLocator> m_notebookLocator;
    NotebookClaim *m_notebookClaim;
    NotebookTransfer *m_transfer;          // export et import chiffrés (enfant Qt)
    bool m_notebookBusy = false;           // import en cours
    QString m_notebookDir;                 // cahier demandé ou ouvert
    NotebookSpace *m_notebook = nullptr;   // créé à la première bascule
    QString m_offeredNotebook;             // dossier du bandeau m_notebookBar
    QString m_allowedNotebook;             // ouvert comme projet malgré le bandeau
};
