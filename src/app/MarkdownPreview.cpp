#include "app/MarkdownPreview.h"

#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"
#include "editor/Theme.h"
#include "ui/MarkdownView.h"
#include "ui/SidePages.h"

#include <QDesktopServices>
#include <QSplitter>
#include <QUrl>

MarkdownPreview::MarkdownPreview(const Config *config, EditorColumns *columns, SidePages *pages, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_columns(columns)
    , m_pages(pages)
{
    connect(m_columns, &EditorColumns::currentEditorChanged, this, &MarkdownPreview::follow);
    // Fichier montré fermé dans la colonne inactive : l'éditeur courant, lui, n'a pas changé.
    connect(m_columns, &EditorColumns::shownEditorsChanged, this, [this] { follow(m_columns->currentEditor()); });
}

void MarkdownPreview::applyTheme(const Theme &theme)
{
    if (m_view)
        m_view->setTheme(theme);
}

MarkdownView *MarkdownPreview::ensureView()
{
    if (m_view)
        return m_view;
    m_view = new MarkdownView(m_pages->splitter());
    m_pages->add(m_view);
    m_view->setTheme(Theme::byName(m_config->themeName()));
    connect(m_view, &MarkdownView::closeRequested, this, &MarkdownPreview::close);
    connect(m_view, &MarkdownView::message, this,
            [this](const QString &text) { Q_EMIT message(text, MessageTime::Normal); });
    connect(m_view, &MarkdownView::openRequested, this, [this](const QString &path) { m_columns->openFile(path); });
    connect(m_view, &MarkdownView::externalRequested, this, [](const QUrl &url) { QDesktopServices::openUrl(url); });
    return m_view;
}

void MarkdownPreview::toggle()
{
    if (m_view && m_view->isVisible()) {
        close();
        return;
    }
    EditorTab *editor = m_columns->currentEditor();
    if (!MarkdownView::supports(editor)) {
        Q_EMIT message(tr("L'onglet courant n'est pas du Markdown"), MessageTime::Short);
        return;
    }
    // Le focus reste à l'éditeur : l'aperçu suit la frappe.
    MarkdownView *page = ensureView();
    m_pages->open(page);
    page->setEditor(nullptr, {});   // cachée par une autre page : texte peut-être ancien
    page->setEditor(editor, m_projectDir);
}

void MarkdownPreview::close()
{
    m_pages->close(m_view);
    m_view->setEditor(nullptr, {});
}

void MarkdownPreview::follow(EditorTab *current)
{
    if (!m_view || m_view->isHidden())
        return;
    if (MarkdownView::supports(current))
        m_view->setEditor(current, m_projectDir);
    else if (!m_columns->editors().contains(m_view->editor()))
        close();
}
