#include "app/AiActions.h"

#include "ai/AiClient.h"
#include "ai/AiCommenter.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/Theme.h"
#include "ui/AiResultView.h"
#include "ui/SidePages.h"

#include <QSplitter>

AiActions::AiActions(const Config *config, AiClient *client, SidePages *pages, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_client(client)
    , m_pages(pages)
{
}

bool AiActions::checkConfigured()
{
    if (m_config->ai().isConfigured())
        return true;
    Q_EMIT message(tr("IA non configurée : section « ai » de config.json (url, model, apiKey)"), MessageTime::Long);
    return false;
}

void AiActions::comment(EditorTab *editor)
{
    if (!editor || !checkConfigured())
        return;
    if (!m_commenter) {
        m_commenter = new AiCommenter(m_client, this);
        // Message gardé jusqu'au suivant pendant la requête, temporaire ensuite.
        connect(m_commenter, &AiCommenter::message, this, [this](const QString &text) {
            Q_EMIT message(text, m_commenter->isBusy() ? MessageTime::Kept : MessageTime::Long);
        });
    }
    m_commenter->start(editor, m_config->ai());
}

void AiActions::review(EditorTab *editor, AiReviewer::Task task)
{
    if (!editor || !checkConfigured())
        return;
    if (!m_reviewer) {
        m_reviewer = new AiReviewer(m_client, this);
        connect(m_reviewer, &AiReviewer::message, this,
                [this](const QString &text) { Q_EMIT message(text, MessageTime::Long); });
        connect(m_reviewer, &AiReviewer::started, this, [this](const QString &title, const QString &origin) {
            AiResultView *page = ensureResult();
            page->showPending(title, origin);
            m_pages->open(page);
        });
        connect(m_reviewer, &AiReviewer::answered, this, [this](const QString &markdown) {
            if (m_result)
                m_result->showAnswer(markdown);
        });
        connect(m_reviewer, &AiReviewer::failed, this, [this](const QString &error) {
            if (m_result && m_result->isVisible())
                m_result->showError(error);
            Q_EMIT message(error, MessageTime::Long);
        });
    }
    m_reviewer->start(editor, m_config->ai(), task);
}

void AiActions::applyTheme(const Theme &theme)
{
    if (m_result)
        m_result->setTheme(theme);
}

AiResultView *AiActions::ensureResult()
{
    if (m_result)
        return m_result;
    m_result = new AiResultView(m_pages->splitter());
    m_pages->add(m_result);
    m_result->setTheme(Theme::byName(m_config->themeName()));
    connect(m_result, &AiResultView::closeRequested, this, [this] { m_pages->close(m_result); });
    return m_result;
}
