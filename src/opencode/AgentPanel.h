#pragma once

// Colonne de droite de l'appli « Agents » : l'agent ouvert, ses dossiers et ses terminaux.
// Vide quand le fichier ouvert n'est pas un agent. Ouvrir un agent ne lance jamais rien.
//
// Elle ne fait que demander : AgentSpace enregistre le fichier, lance et écrit les réglages.

#include "editor/Theme.h"
#include "opencode/AgentCatalog.h"

#include <QHash>
#include <QStringList>
#include <QWidget>

#include <optional>

class AgentRuns;
class AgentTerminals;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class TerminalPanel;

class AgentPanel : public QWidget
{
    Q_OBJECT

public:
    // runs : ceux de la fenêtre (non propriétaire).
    explicit AgentPanel(AgentRuns *runs, QWidget *parent = nullptr);

    AgentTerminals *terminals() const { return m_terminals; }
    // nullopt : rien à montrer. folders : dossiers de l'agent, tels qu'écrits.
    void setAgent(const std::optional<AgentCatalog::Entry> &agent, const QStringList &folders);
    const std::optional<AgentCatalog::Entry> &agent() const { return m_agent; }
    void setTheme(const Theme &theme);
    // Dossier choisi : son terminal est affiché.
    QString currentFolder() const { return m_folder; }
    void setCurrentFolder(const QString &folder);
    QString task() const;
    // Terminal où l'on tape ; nullptr : aucun.
    TerminalPanel *focusedTerminal() const;
    // Refait les lignes des dossiers (agent lancé, arrêté…).
    void refresh();

    static QString defaultTask();
    // Modèle et règles écrites dans le fichier, en texte riche ; aussi pour la page du code.
    static QString rulesText(const AgentFile &file, const Theme &theme);

    // Pour les tests : boutons d'une ligne.
    QPushButton *runButton(int row) const { return m_runButtons.value(row); }
    QPushButton *openButton(int row) const { return m_openButtons.value(row); }
    QLineEdit *taskField() const { return m_task; }
    QPushButton *runAllButton() const { return m_runAll; }
    QLabel *summary() const { return m_summary; }

Q_SIGNALS:
    void runRequested(const QStringList &folders);
    void stopRequested(const QString &folder);
    void openRequested(const QString &folder);
    void addFolderRequested();
    void removeFolderRequested(const QString &folder);
    // Agent appelé par un chef.
    void agentRequested(const QString &name);

protected:
    void showEvent(QShowEvent *event) override;

private:
    QWidget *makeRow(const QString &folder, bool launchable);
    void showTerminal();

    std::optional<AgentCatalog::Entry> m_agent;
    QStringList m_folders;
    QString m_folder;
    QHash<QString, QString> m_tasks;   // consigne saisie, par agent
    Theme m_theme = Theme::dark();

    QWidget *m_header;    // enfants Qt ; panneau du haut, vide sans agent
    QWidget *m_content;
    QLabel *m_title;
    QLabel *m_summary;
    QLabel *m_calls;
    QLabel *m_note;
    QWidget *m_launch;    // consigne, dossiers et boutons
    QLineEdit *m_task;
    QScrollArea *m_rows;
    QPushButton *m_add;
    QPushButton *m_remove;
    QPushButton *m_runAll;
    AgentRuns *m_runs;
    AgentTerminals *m_terminals;
    QList<QPushButton *> m_runButtons;
    QList<QPushButton *> m_openButtons;
};
