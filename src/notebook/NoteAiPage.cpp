#include "notebook/NoteAiPage.h"

#include "ai/AiNoteWriter.h"
#include "editor/EditorTab.h"
#include "notebook/FrontMatter.h"
#include "notebook/NoteTemplates.h"
#include "ui/AiProposalView.h"
#include "ui/MarkdownView.h"
#include "ui/SidePages.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QSplitter>

NoteAiPage::NoteAiPage(const QString &dir, const NoteTemplates *templates, SidePages *pages, QObject *parent)
    : QObject(parent)
    , m_dir(dir)
    , m_templates(templates)
    , m_pages(pages)
{
}

bool NoteAiPage::isOpen() const
{
    return m_view && !m_view->isHidden();
}

EditorTab *NoteAiPage::editor() const
{
    return m_writer ? m_writer->editor() : nullptr;
}

void NoteAiPage::ensureWriter(AiClient *client)
{
    if (m_writer)
        return;
    m_writer = new AiNoteWriter(client, this);
    connect(m_writer, &AiNoteWriter::message, this, &NoteAiPage::message);
    connect(m_writer, &AiNoteWriter::failed, this, [this](const QString &error) {
        if (isOpen())
            m_view->showError(error);
    });
    connect(m_writer, &AiNoteWriter::proposed, this, [this](const QString &original, const QString &proposal) {
        if (!isOpen() || !m_writer->editor())
            return;
        // Le clavier va à la page s'il était dans la note ou dans la page : accepter ou
        // refuser tout de suite.
        const bool focus = m_writer->editor()->hasFocus() || m_view->isAncestorOf(QApplication::focusWidget());
        m_view->showProposal(m_writer->editor(), original, proposal);
        if (focus)
            m_view->focusProposal();
    });
}

void NoteAiPage::ensureView()
{
    if (m_view)
        return;
    m_view = new AiProposalView(m_pages->splitter());
    m_pages->add(m_view);
    m_view->setTheme(m_theme);
    connect(m_view, &AiProposalView::acceptRequested, this, [this] { close(true); });
    connect(m_view, &AiProposalView::rejectRequested, this, [this] { close(false); });
}

QString NoteAiPage::templateFor(const EditorTab *editor, bool draft) const
{
    // D'après la propriété « type: » ; pour une fiche à rédiger, sinon d'après son dossier
    // (note créée à la main dans « Contacts »).
    const QString type = FrontMatter::value(FrontMatter::read(editor->text()), QStringLiteral("type"));
    const QString name = type.isEmpty() ? QString() : m_templates->forType(type).name;
    if (!name.isEmpty() || !draft || editor->isUntitled())
        return name;
    const QString folder = QDir(m_dir).relativeFilePath(QFileInfo(editor->filePath()).path());
    return folder.startsWith(QLatin1String("..")) ? QString() : m_templates->forFolder(folder);
}

void NoteAiPage::start(EditorTab *editor, AiClient *client, const AiSettings &settings, bool draft)
{
    if (!editor || !MarkdownView::supports(editor)) {
        Q_EMIT message(tr("IA : ouvrir d'abord une note"));
        return;
    }
    if (isOpen()) {
        m_view->focusProposal();
        return;
    }
    ensureWriter(client);
    const QString name = templateFor(editor, draft);
    const QString templateText = m_templates->templateText(name);
    if (draft && templateText.isEmpty()) {
        Q_EMIT message(tr("IA : pas de modèle pour cette note (ni « type: » ni dossier d'un modèle) ; "
                          "ctrl-alt-r pour une simple réécriture"));
        return;
    }
    if (!m_writer->start(editor, settings, templateText, draft ? AiNoteWriter::Mode::Draft : AiNoteWriter::Mode::Rewrite))
        return;
    ensureView();
    m_view->showPending(draft ? tr("Rédaction") : tr("Réécriture"),
                        templateText.isEmpty() ? tr("sans modèle") : tr("modèle %1").arg(name));
    m_view->show();
    Q_EMIT opened(m_view);
}

void NoteAiPage::close(bool accepted)
{
    if (!isOpen())
        return;
    const bool hadFocus = m_view->isAncestorOf(QApplication::focusWidget());
    EditorTab *editor = m_writer->editor();
    m_view->clear();   // marques retirées avant le remplacement
    if (accepted)
        m_writer->accept();
    else
        m_writer->reject();
    m_view->hide();
    Q_EMIT closed(editor, hadFocus);
}

void NoteAiPage::applyTheme(const Theme &theme)
{
    m_theme = theme;
    if (m_view)
        m_view->setTheme(theme);
}
