#pragma once

// Appli « Agents » : les fichiers d'opencode à gauche, leur texte au milieu, l'exécution à
// droite. Le texte est un onglet ordinaire, sans enregistrement automatique : un agent à
// moitié écrit ne doit pas pouvoir être lancé.

#include "app/AppSpace.h"
#include "opencode/AgentCatalog.h"

#include <QKeySequence>
#include <QMap>

#include <functional>

class AgentPanel;
class AgentRuns;
class AgentTree;
class BackupStore;
class DiskChangeBar;
class EditorTab;
class EditorColumns;
class EditorTabs;
class FileActions;
class FileSyncController;
class FindBar;
class NoticeBar;
class QFileSystemWatcher;
class QTimer;

class AgentSpace : public AppSpace
{
    Q_OBJECT

public:
    struct NewAgent
    {
        QString name;   // vide : annulé
        bool inProject = false;
    };
    using AgentAsker = std::function<NewAgent(const QString &project)>;
    using FolderAsker = std::function<QString()>;
    using Confirm = std::function<bool(const QString &question)>;

    // stateDir : copies de secours. globalDir : ~/.config/opencode, sauf dans les tests.
    AgentSpace(QMenu *menu, const QString &stateDir, const QString &globalDir, QWidget *parent = nullptr);

    QString title() const override;
    void applySettings(const Config &config, const Theme &theme) override;
    bool prepareClose() override;
    void finishClose() override;
    void focusMain() override;
    EditorTabs *tabs() const override { return m_tabs; }
    FindBar *findBar() const override { return m_findBar; }
    bool supports(const QString &command) const override;
    void setReservedKeys(const QList<QKeySequence> &editor, const QList<QKeySequence> &terminal) override;

    // Projet ouvert dans le code ; vide : aucun.
    void setProject(const QString &dir);
    // Relit les fichiers.
    void reload();
    void newAgent();

    AgentTree *tree() const { return m_tree; }
    AgentPanel *panel() const { return m_panel; }
    AgentRuns *runs() const;
    FileActions *fileActions() const { return m_fileActions; }
    const QList<AgentCatalog::Entry> &entries() const { return m_entries; }

    void setAgentAsker(AgentAsker asker) { m_askAgent = std::move(asker); }
    void setFolderAsker(FolderAsker asker) { m_askFolder = std::move(asker); }
    void setConfirm(Confirm confirm) { m_confirm = std::move(confirm); }

private:
    void buildLayout();
    void connectParts();
    void showEditor(EditorTab *editor);
    const AgentCatalog::Entry *entryOf(const QString &path) const;
    QStringList foldersOf(const AgentCatalog::Entry &agent) const;
    void setFolders(const QString &agent, const QStringList &folders);
    void run(const QStringList &folders);
    // Agents que opencode trouverait dans ce dossier, avant ceux qui valent partout.
    static QStringList localAgents(const QString &folder);
    void updateRunning();
    void watch();
    // Agent en cours : ni renommé, ni jeté.
    bool isFree(const QString &path);

    QString m_globalDir;
    QString m_project;
    QList<AgentCatalog::Entry> m_entries;
    QMap<QString, QStringList> m_folders;

    QWidget *m_treePanel;   // enfants Qt
    AgentTree *m_tree;
    QWidget *m_editorArea;
    DiskChangeBar *m_diskBar;
    NoticeBar *m_recoveryBar;
    EditorTabs *m_tabs;
    EditorColumns *m_columns;       // m_tabs seule : ce qu'attendent les classes communes au code
    FindBar *m_findBar;
    AgentPanel *m_panel;
    FileSyncController *m_fileSync;
    BackupStore *m_backups;
    FileActions *m_fileActions;
    QFileSystemWatcher *m_watcher;
    QTimer *m_reloadTimer;
    AgentAsker m_askAgent;
    FolderAsker m_askFolder;
    Confirm m_confirm;
};
