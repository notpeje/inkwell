#include "ui/AiResultView.h"

#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QTextBrowser>
#include <QTextDocument>
#include <QToolButton>
#include <QVBoxLayout>

AiResultView::AiResultView(QWidget *parent)
    : QWidget(parent)
    , m_title(new QLabel(this))
    , m_origin(new QLabel(this))
    , m_browser(new QTextBrowser(this))
{
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    m_title->setTextFormat(Qt::PlainText);
    m_origin->setTextFormat(Qt::PlainText);   // nom de fichier venu du projet
    auto *close = new QToolButton(this);
    close->setText(QStringLiteral("×"));
    close->setToolTip(tr("Fermer"));
    close->setAutoRaise(true);

    auto *header = new QHBoxLayout;
    header->setContentsMargins(8, 6, 4, 6);
    auto *labels = new QVBoxLayout;
    labels->setSpacing(2);
    labels->addWidget(m_title);
    labels->addWidget(m_origin);
    header->addLayout(labels, 1);
    header->addWidget(close, 0, Qt::AlignTop);

    // Réponse de l'IA : aucun lien suivi, aucune ressource chargée (images distantes…).
    m_browser->setOpenLinks(false);
    m_browser->setOpenExternalLinks(false);
    m_browser->setFrameShape(QFrame::NoFrame);
    m_browser->document()->setDocumentMargin(10);
    m_browser->installEventFilter(this);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(header);
    layout->addWidget(m_browser, 1);

    connect(close, &QToolButton::clicked, this, &AiResultView::closeRequested);
}

void AiResultView::setTheme(const Theme &theme)
{
    QPalette pal = m_browser->palette();
    pal.setColor(QPalette::Base, theme.background);
    pal.setColor(QPalette::Text, theme.foreground);
    pal.setColor(QPalette::Highlight, theme.selection);
    pal.setColor(QPalette::HighlightedText, theme.foreground);
    m_browser->setPalette(pal);
    // Blocs de code du Markdown : police à chasse fixe du système.
    m_browser->document()->setDefaultStyleSheet(
        QStringLiteral("code, pre { font-family: \"%1\"; }")
            .arg(QFontDatabase::systemFont(QFontDatabase::FixedFont).family()));
}

void AiResultView::showPending(const QString &title, const QString &origin)
{
    m_title->setText(title);
    m_origin->setText(origin);
    m_browser->setPlainText(tr("En attente de l'IA…"));
}

void AiResultView::showAnswer(const QString &markdown)
{
    // HTML brut de la réponse ignoré : texte de l'IA affiché, jamais interprété.
    m_browser->document()->setMarkdown(markdown, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub
                                                                                 | QTextDocument::MarkdownNoHTML));
}

void AiResultView::showError(const QString &error)
{
    m_browser->setPlainText(error);
}

QString AiResultView::title() const
{
    return m_title->text();
}

QString AiResultView::origin() const
{
    return m_origin->text();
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
