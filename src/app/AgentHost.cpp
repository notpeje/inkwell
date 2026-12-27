#include "app/AgentHost.h"

#include "app/KeymapManager.h"
#include "config/Config.h"
#include "editor/Theme.h"
#include "opencode/AgentCatalog.h"
#include "opencode/AgentRuns.h"
#include "ui/SidePages.h"

#include <QSplitter>

AgentHost::AgentHost(const Config *config, const KeymapManager *keymap, SidePages *pages, QWidget *window)
    : QObject(window)
    , m_config(config)
    , m_keymap(keymap)
    , m_pages(pages)
    , m_window(window)
{
}

AgentRuns *AgentHost::runs()
{
    if (m_runs)
        return m_runs;
    m_runs = new AgentRuns(m_window);
    applyToRuns();
    connect(m_runs, &AgentRuns::changed, this, [this] { Q_EMIT runningCountChanged(m_runs->runningCount()); });
    connect(m_runs, &AgentRuns::finished, this, [this](const QString &agent, const QString &dir) {
        Q_EMIT message(tr("%1 a terminé dans %2").arg(agent, AgentRuns::shortened(dir)), MessageTime::Long);
        Q_EMIT filesTouched();
    });
    connect(m_runs, &AgentRuns::outputReceived, this, &AgentHost::filesTouched);
    return m_runs;
}

TerminalPanel *AgentHost::focusedTerminal() const
{
    return m_page && m_page->isVisible() ? m_page->focusedTerminal() : nullptr;
}

void AgentHost::setProject(const QString &dir)
{
    m_project = dir;
    if (m_page)
        m_page->setProject(dir);
}

void AgentHost::applyToRuns()
{
    m_runs->setProgram(m_config->agents().program);
    m_runs->applySettings(m_config->terminal(), m_config->editor());
    m_runs->setReservedKeys(m_keymap->terminalShortcuts());
}

void AgentHost::applyToPage()
{
    m_page->setTheme(Theme::byName(m_config->themeName()));
    m_page->setFolders(m_config->agents().folders);
}

void AgentHost::applySettings()
{
    if (m_runs)
        applyToRuns();
    if (m_page)
        applyToPage();
}

void AgentHost::toggle()
{
    if (m_page && m_page->isVisible()) {
        m_page->hide();
        Q_EMIT editorFocusRequested();   // où que soit le curseur
        return;
    }
    if (!m_page) {
        m_page = new AgentPage(runs(), AgentCatalog::globalDir(), m_pages->splitter());
        m_pages->add(m_page, QPalette::NoRole);   // ses deux panneaux ont leur fond
        connect(m_page, &AgentPage::message, this, [this](const QString &text) { Q_EMIT message(text, MessageTime::Long); });
        connect(m_page, &AgentPage::agentsRequested, this, &AgentHost::agentsRequested);
        connect(m_page, &AgentPage::widthWanted, this, [this](int width) { m_pages->resize(m_page, width); });
        m_page->setPrepare(m_prepare);
        m_page->setProject(m_project);
        applyToPage();
    }
    // Largeur gardée d'une fois à l'autre : rétréci, le terminal couperait ses lignes.
    m_pages->open(m_page, m_page->terminalWidth());
    // Terminal arrivé de l'appli à l'ouverture : sa largeur n'était pas connue avant.
    if (const int width = m_page->terminalWidth(); width > m_page->width())
        m_pages->resize(m_page, width);
    m_page->focusTask();
}

void AgentHost::setPrepare(AgentPage::Prepare prepare)
{
    m_prepare = std::move(prepare);
    if (m_page)
        m_page->setPrepare(m_prepare);
}

bool AgentHost::confirmClose()
{
    return !m_runs || m_runs->confirmClose();
}

void AgentHost::stopAll()
{
    if (m_runs)
        m_runs->stopAll();
}
