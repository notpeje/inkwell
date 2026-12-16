#include "ui/AiResultView.h"

#include "ui/MarkdownBrowser.h"
#include "ui/PanelHeader.h"

#include <QVBoxLayout>

AiResultView::AiResultView(QWidget *parent)
    : QWidget(parent)
    , m_header(new PanelHeader(tr("Fermer"), this))
    , m_browser(new MarkdownBrowser(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(m_browser, 1);

    connect(m_header, &PanelHeader::closeRequested, this, &AiResultView::closeRequested);
    connect(m_browser, &MarkdownBrowser::closeRequested, this, &AiResultView::closeRequested);
}

void AiResultView::setTheme(const Theme &theme)
{
    m_browser->setTheme(theme);
}

void AiResultView::showPending(const QString &title, const QString &origin)
{
    m_header->setTitle(title);
    m_header->setSummary(origin);
    m_browser->showText(tr("En attente de l'IA…"));
}

void AiResultView::showAnswer(const QString &markdown)
{
    m_browser->showMarkdown(markdown);   // sans dossier : aucune image lue
}

void AiResultView::showError(const QString &error)
{
    m_browser->showText(error);
}

QString AiResultView::title() const
{
    return m_header->title();
}

QString AiResultView::origin() const
{
    return m_header->summary();
}

void AiResultView::focusText()
{
    m_browser->setFocus();
}
