#include "ui/AiResultView.h"

#include "editor/CodeFont.h"
#include "ui/PanelHeader.h"

#include <QKeyEvent>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QVBoxLayout>

#include <utility>

AiResultView::AiResultView(QWidget *parent)
    : QWidget(parent)
    , m_header(new PanelHeader(tr("Fermer"), this))
    , m_browser(new QTextBrowser(this))
{
    // Réponse de l'IA : aucun lien suivi, aucune ressource chargée (images distantes…).
    m_browser->setOpenLinks(false);
    m_browser->setOpenExternalLinks(false);
    m_browser->setFrameShape(QFrame::NoFrame);
    m_browser->document()->setDocumentMargin(12);
    m_browser->installEventFilter(this);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(m_browser, 1);

    connect(m_header, &PanelHeader::closeRequested, this, &AiResultView::closeRequested);
}

void AiResultView::setTheme(const Theme &theme)
{
    QPalette pal = m_browser->palette();
    pal.setColor(QPalette::Base, theme.panelBackground);
    pal.setColor(QPalette::Text, theme.foreground);
    pal.setColor(QPalette::Highlight, theme.selection);
    pal.setColor(QPalette::HighlightedText, theme.foreground);
    m_browser->setPalette(pal);
    m_codeBackground = theme.background;
    styleCode();
}

void AiResultView::showPending(const QString &title, const QString &origin)
{
    m_header->setTitle(title);
    m_header->setSummary(origin);
    m_browser->setPlainText(tr("En attente de l'IA…"));
}

void AiResultView::showAnswer(const QString &markdown)
{
    // HTML brut de la réponse ignoré : texte de l'IA affiché, jamais interprété.
    m_browser->document()->setMarkdown(markdown, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub
                                                                                 | QTextDocument::MarkdownNoHTML));
    styleCode();
}

void AiResultView::styleCode()
{
    // Code du Markdown (Qt lui met la police à chasse fixe du système) : police du code, et
    // fond de l'éditeur pour le distinguer du texte.
    QTextDocument *document = m_browser->document();
    const QStringList families{CodeFont::font().family()};
    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        const QTextBlockFormat format = block.blockFormat();
        const bool codeBlock =
            format.hasProperty(QTextFormat::BlockCodeFence) || format.hasProperty(QTextFormat::BlockCodeLanguage);
        // Positions d'abord : changer un format pendant le parcours invalide l'itérateur.
        QList<std::pair<int, int>> ranges;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            if (const QTextFragment f = it.fragment(); codeBlock || f.charFormat().fontFixedPitch())
                ranges << std::pair(f.position(), f.position() + f.length());
        }
        QTextCursor cursor(document);
        QTextCharFormat code;
        code.setFontFamilies(families);
        code.setBackground(m_codeBackground);
        for (const auto &[from, to] : std::as_const(ranges)) {
            cursor.setPosition(from);
            cursor.setPosition(to, QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(code);
        }
        if (codeBlock) {
            cursor.setPosition(block.position());
            QTextBlockFormat back;
            back.setBackground(m_codeBackground);
            cursor.mergeBlockFormat(back);
        }
    }
}

void AiResultView::showError(const QString &error)
{
    m_browser->setPlainText(error);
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

bool AiResultView::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_browser && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        auto *key = static_cast<QKeyEvent *>(event);
        // ctrl-c et ctrl-a restent au texte (pas aux commandes de l'éditeur).
        if (event->type() == QEvent::ShortcutOverride && key->modifiers() == Qt::ControlModifier
            && (key->key() == Qt::Key_C || key->key() == Qt::Key_A)) {
            event->accept();
            return false;
        }
        if (key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier) {
            event->accept();
            if (event->type() == QEvent::KeyPress)
                Q_EMIT closeRequested();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
