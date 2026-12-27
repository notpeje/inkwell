#pragma once

// Agents opencode de la fenêtre : les exécutions, communes au code et à l'appli « Agents », et la
// page « Agent » à droite des éditeurs. Rien n'est créé avant le premier usage.

#include "app/MessageTime.h"
#include "opencode/AgentPage.h"

#include <QObject>

class AgentRuns;
class Config;
class KeymapManager;
class SidePages;
class TerminalPanel;

class AgentHost : public QObject
{
    Q_OBJECT

public:
    AgentHost(const Config *config, const KeymapManager *keymap, SidePages *pages, QWidget *window);

    AgentRuns *runs();                                      // créées au besoin
    AgentRuns *existingRuns() const { return m_runs; }      // nullptr avant le premier usage
    AgentPage *page() const { return m_page; }              // idem
    TerminalPanel *focusedTerminal() const;

    void setProject(const QString &dir);
    // Réglages, thème et raccourcis relus.
    void applySettings();
    // agent:toggle : montre la page, curseur dans la consigne, ou la cache.
    void toggle();
    // L'appli « Agents », une fois créée, enregistre ce qu'elle a de modifié avant un lancement.
    void setPrepare(AgentPage::Prepare prepare);

    // Avant de fermer la fenêtre ; faux : annulé.
    bool confirmClose();
    void stopAll();

Q_SIGNALS:
    void message(const QString &text, MessageTime time);
    void agentsRequested(const QString &path);
    void editorFocusRequested();
    void runningCountChanged(int count);
    // Un agent écrit ou vient de finir : des fichiers ont pu changer.
    void filesTouched();

private:
    void applyToRuns();
    void applyToPage();

    const Config *m_config;
    const KeymapManager *m_keymap;
    SidePages *m_pages;
    QWidget *m_window;
    QString m_project;
    AgentPage::Prepare m_prepare;
    AgentRuns *m_runs = nullptr;   // enfants Qt de la fenêtre
    AgentPage *m_page = nullptr;
};
