#include "ui/MarkdownView.h"

#include "editor/EditorTab.h"
#include "editor/Theme.h"
#include "ui/MarkdownBrowser.h"
#include "ui/PanelHeader.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QScrollBar>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int Delay = 250;   // ms après une frappe, plus pour un texte long à rendre

} // namespace

MarkdownView::MarkdownView(QWidget *parent)
    : QWidget(parent)
    , m_header(new PanelHeader(tr("Fermer (échap)"), this))
    , m_browser(new MarkdownBrowser(this))
    , m_timer(new QTimer(this))
{
    m_header->setTitle(tr("Aperçu"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(m_browser, 1);

    m_timer->setSingleShot(true);
    m_timer->setInterval(Delay);
    connect(m_timer, &QTimer::timeout, this, &MarkdownView::refresh);
    connect(m_header, &PanelHeader::closeRequested, this, &MarkdownView::closeRequested);
    connect(m_browser, &MarkdownBrowser::closeRequested, this, &MarkdownView::closeRequested);
    connect(m_browser, &QTextBrowser::anchorClicked, this, &MarkdownView::onLink);
    // Vraie destination d'un lien survolé : son texte peut en annoncer une autre.
    connect(m_browser, &QTextBrowser::highlighted, this,
            [this](const QUrl &url) { Q_EMIT message(url.toDisplayString()); });
}

bool MarkdownView::supports(const EditorTab *editor)
{
    return editor && editor->language() == QLatin1String("markdown");
}

void MarkdownView::setClosable(bool closable)
{
    m_header->setClosable(closable);
}

void MarkdownView::setTheme(const Theme &theme)
{
    m_browser->setTheme(theme);
}

void MarkdownView::setEditor(EditorTab *editor, const QString &projectDir)
{
    const QString name = editor ? editor->displayName() : QString();
    if (editor == m_editor && projectDir == m_projectDir && name == m_header->summary())
        return;
    const bool other = editor != m_editor;
    if (other && m_editor)
        disconnect(m_editor, nullptr, this, nullptr);
    m_editor = editor;
    m_projectDir = projectDir;
    m_header->setSummary(name);
    if (!editor) {
        m_browser->clear();
        return;
    }
    if (other) {
        connect(editor, &QsciScintilla::textChanged, this, [this] {
            if (isVisible() && !m_timer->isActive())
                m_timer->start();
        });
    }
    refresh();
    if (other)
        m_browser->verticalScrollBar()->setValue(0);
}

void MarkdownView::refresh()
{
    m_timer->stop();
    if (!m_editor)
        return;
    m_baseDir = m_editor->isUntitled() ? QString() : QFileInfo(m_editor->filePath()).absolutePath();
    const bool inProject = !m_projectDir.isEmpty()
        && QString(m_baseDir + QLatin1Char('/')).startsWith(m_projectDir + QLatin1Char('/'));
    m_rootDir = inProject ? m_projectDir : m_baseDir;
    if (m_editor->length() > MaxTextSize) {
        m_browser->showText(tr("Fichier trop gros pour un aperçu."));
        return;
    }
    QElapsedTimer clock;
    clock.start();
    const QString text = m_editor->text();
    m_browser->showMarkdown(m_filter ? m_filter(text, m_editor->filePath()) : text, m_baseDir, m_rootDir);
    m_timer->setInterval(std::max(Delay, int(std::min<qint64>(clock.elapsed() * 4, 5000))));
}

QString MarkdownView::summary() const
{
    return m_header->summary();
}

void MarkdownView::onLink(const QUrl &url)
{
    const QString scheme = url.scheme().toLower();
    if (scheme == QLatin1String("http") || scheme == QLatin1String("https") || scheme == QLatin1String("mailto")) {
        Q_EMIT externalRequested(url);
        return;
    }
    if (scheme.isEmpty() && url.host().isEmpty() && url.path().isEmpty() && url.hasFragment()) {
        if (!m_browser->scrollToHeading(url.fragment(QUrl::FullyDecoded)))
            Q_EMIT message(tr("Titre introuvable : %1").arg(url.toDisplayString()));
        return;
    }
    const QString file = MarkdownBrowser::localFile(url, m_baseDir, m_rootDir);
    if (file.isEmpty())
        Q_EMIT message(tr("Lien non suivi (absent ou hors du projet) : %1").arg(url.toDisplayString()));
    else
        Q_EMIT openRequested(file);
}
