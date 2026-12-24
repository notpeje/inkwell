#include "app/GitPages.h"

#include "config/Config.h"
#include "editor/Theme.h"
#include "git/GitRepository.h"
#include "ui/GitChangesView.h"
#include "ui/GitGraphView.h"
#include "ui/SidePages.h"

#include <QSplitter>

#include <algorithm>
#include <QDir>
#include <utility>

GitPages::GitPages(const Config *config, SidePages *pages, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_pages(pages)
{
}

void GitPages::setRepository(GitRepository *repository)
{
    m_repository = repository;
    connect(repository, &GitRepository::refreshed, this, [this] {
        if (m_changes && !m_changes->isHidden())
            m_changes->reload();
        showPendingChanges();
    });
    connect(repository, &GitRepository::changed, this, &GitPages::onRepositoryChanged);
}

void GitPages::applyTheme(const Theme &theme)
{
    if (m_graph)
        m_graph->setTheme(theme);
    if (m_changes)
        m_changes->setTheme(theme);
}

bool GitPages::checkRepository()
{
    if (m_repository && m_repository->isRepository())
        return true;
    Q_EMIT message(tr("Pas de dépôt Git dans le dossier ouvert"), MessageTime::Short);
    return false;
}

GitGraphView *GitPages::ensureGraph()
{
    if (m_graph)
        return m_graph;
    m_graph = new GitGraphView(m_pages->splitter());
    m_pages->add(m_graph);
    m_graph->setTheme(Theme::byName(m_config->themeName()));
    connect(m_graph, &GitGraphView::closeRequested, this, [this] { m_pages->close(m_graph); });
    connect(m_graph, &GitGraphView::message, this,
            [this](const QString &text) { Q_EMIT message(text, MessageTime::Short); });
    return m_graph;
}

GitChangesView *GitPages::ensureChanges()
{
    if (m_changes)
        return m_changes;
    m_changes = new GitChangesView(m_pages->splitter());
    m_pages->add(m_changes);
    m_changes->setTheme(Theme::byName(m_config->themeName()));
    connect(m_changes, &GitChangesView::closeRequested, this, [this] { m_pages->close(m_changes); });
    connect(m_changes, &GitChangesView::message, this,
            [this](const QString &text) { Q_EMIT message(text, MessageTime::Short); });
    connect(m_changes, &GitChangesView::errorOccurred, this,
            [this](const QString &error) { Q_EMIT message(tr("Git : %1").arg(error), MessageTime::Long); });
    connect(m_changes, &GitChangesView::openRequested, this, &GitPages::openRequested);
    connect(m_changes, &GitChangesView::repositoryChanged, this, [this] {
        if (m_repository)
            m_repository->refresh();
    });
    return m_changes;
}

void GitPages::toggleGraph()
{
    if (m_graph && m_graph->isVisible()) {
        m_pages->close(m_graph);
        return;
    }
    if (!checkRepository())
        return;
    GitGraphView *page = ensureGraph();
    page->setDir(m_repository->topLevel());
    updateWorkingChanges();
    page->reload();
    m_pages->open(page);
    page->focusList();
}

void GitPages::toggleChanges()
{
    if (m_changes && m_changes->isVisible()) {
        m_pages->close(m_changes);
        return;
    }
    if (!checkRepository())
        return;
    GitChangesView *page = ensureChanges();
    page->setDir(m_repository->topLevel());
    page->reload();
    m_pages->open(page);
    page->focusList();
}

void GitPages::showChangesWhenKnown(const QString &dir)
{
    m_changesWanted = QDir(dir).absolutePath();
    if (m_repository && m_repository->root() == m_changesWanted)
        m_repository->refresh();
}

void GitPages::showPendingChanges()
{
    if (m_changesWanted.isEmpty() || !m_repository->hasStatus())
        return;
    if (std::exchange(m_changesWanted, {}) != m_repository->root())
        return;
    const auto &files = m_repository->status().files;
    const bool present = std::any_of(files.cbegin(), files.cend(), [](const GitRepository::FileStatus &f) { return f.index != '!'; });
    if (present && !(m_changes && m_changes->isVisible()))
        toggleChanges();
}

void GitPages::onRepositoryChanged()
{
    if (m_changes) {
        m_changes->setDir(m_repository->topLevel());   // autre projet : jamais le dépôt d'avant
        if (!m_repository->isRepository())
            m_pages->close(m_changes);
    }
    if (!m_graph || m_graph->isHidden())
        return;
    if (!m_repository->isRepository()) {
        m_graph->setDir({});
        m_pages->close(m_graph);
        return;
    }
    m_graph->setDir(m_repository->topLevel());
    updateWorkingChanges();
    m_graph->reload();
}

void GitPages::updateWorkingChanges()
{
    const GitRepository::Status &status = m_repository->status();
    const bool present = std::any_of(status.files.cbegin(), status.files.cend(),
                                     [](const GitRepository::FileStatus &f) { return f.index != '!'; });
    m_graph->setWorkingChanges(present, status.oid);
}
