#pragma once

// Page « Agent » à droite des éditeurs : choisir un agent du projet ouvert, lire ses règles, lui
// donner une consigne, le lancer à la racine du projet et suivre son terminal.
//
// Les exécutions sont celles d'AgentRuns, communes avec l'appli « Agents ». Les fichiers ne sont
// lus et surveillés que tant que la page est visible.

#include "editor/Theme.h"
#include "opencode/AgentCatalog.h"

#include <QMap>
#include <QStringList>
#include <QWidget>

#include <functional>

class AgentRuns;
class AgentTerminals;
class QComboBox;
class QFileSystemWatcher;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;
class TerminalPanel;

class AgentPage : public QWidget
{
    Q_OBJECT

public:
    // Avant un lancement : enregistre l'agent s'il est modifié ailleurs. notes : ce qu'il faut en
    // dire. Faux : ne pas lancer.
    using Prepare = std::function<bool(const QString &path, QStringList *notes)>;

    // globalDir : ~/.config/opencode, sauf dans les tests.
    AgentPage(AgentRuns *runs, const QString &globalDir, QWidget *parent = nullptr);

    void setPrepare(Prepare prepare) { m_prepare = std::move(prepare); }
    // Racine du projet ouvert ; vide : aucun.
    void setProject(const QString &dir);
    // Dossiers de chaque agent valable partout (config.json).
    void setFolders(const QMap<QString, QStringList> &folders);
    void setTheme(const Theme &theme);
    // Relit les agents ; sans effet tant que la page est cachée.
    void reload();
    // Curseur dans la consigne, prête à être remplacée ; sinon sur le lien.
    void focusTask();
    // Largeur à redonner à la page quand on la remontre ; 0 : aucun terminal.
    int terminalWidth() const;
    TerminalPanel *focusedTerminal() const;

    // Agents à proposer dans ce projet, chefs d'abord : les siens, puis ceux qui valent partout et
    // dont les dossiers le contiennent, sauf homonyme, sous-agent ou agent désactivé.
    static QList<AgentCatalog::Entry> offered(const QString &project, const QString &globalDir,
                                              const QMap<QString, QStringList> &folders);

    // Pour les tests.
    QComboBox *agents() const { return m_agents; }
    QLabel *rules() const { return m_rules; }
    QLabel *note() const { return m_note; }
    QLabel *link() const { return m_link; }
    QLineEdit *taskField() const { return m_task; }
    QPushButton *runButton() const { return m_run; }
    AgentTerminals *terminals() const { return m_terminals; }

Q_SIGNALS:
    void message(const QString &text);
    // Ouvrir ce fichier dans l'appli « Agents » ; vide : l'appli seulement.
    void agentsRequested(const QString &path);
    // Un terminal plus large que la page vient d'y arriver.
    void widthWanted(int width);

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    const AgentCatalog::Entry *current() const;   // nullptr : aucun agent
    void refresh();
    void run();
    void watch();

    AgentRuns *m_runs;
    QString m_globalDir;
    QString m_project;
    QMap<QString, QStringList> m_folders;
    QList<AgentCatalog::Entry> m_entries;
    QString m_path;       // agent choisi
    QString m_leftover;   // agent en cours qui n'est plus proposé : montré, sans pouvoir être relancé
    int m_followed = 0;   // lancements du projet déjà suivis par la présélection
    Theme m_theme = Theme::dark();
    Prepare m_prepare;

    QWidget *m_header;    // enfants Qt
    QComboBox *m_agents;
    QLabel *m_link;
    QLabel *m_rules;
    QLabel *m_note;       // pourquoi il n'y a rien à lancer
    QWidget *m_launch;    // consigne et bouton
    QLineEdit *m_task;
    QPushButton *m_run;
    AgentTerminals *m_terminals;
    QFileSystemWatcher *m_watcher;
    QTimer *m_reloadTimer;
};
