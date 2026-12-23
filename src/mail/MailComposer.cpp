#include "mail/MailComposer.h"

#include <QAction>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

MailComposer::MailComposer(QWidget *parent)
    : QWidget(parent)
    , m_to(new QLineEdit(this))
    , m_cc(new QLineEdit(this))
    , m_bcc(new QLineEdit(this))
    , m_subject(new QLineEdit(this))
    , m_text(new QPlainTextEdit(this))
    , m_files(new QLabel(this))
    , m_clearFiles(new QPushButton(tr("Retirer"), this))
    , m_send(new QPushButton(tr("Envoyer"), this))
{
    m_to->setPlaceholderText(tr("adresse@exemple.fr, autre@exemple.fr"));
    auto *form = new QFormLayout;
    form->addRow(tr("À"), m_to);
    form->addRow(tr("Copie"), m_cc);
    form->addRow(tr("Copie cachée"), m_bcc);
    form->addRow(tr("Objet"), m_subject);
    m_text->setTabChangesFocus(true);
    m_text->setFrameShape(QFrame::NoFrame);
    m_files->setTextFormat(Qt::PlainText);
    m_files->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto *attach = new QPushButton(tr("Joindre…"), this);
    auto *discard = new QPushButton(tr("Abandonner"), this);
    m_send->setToolTip(tr("Envoyer (Ctrl+Entrée)"));
    auto *buttons = new QHBoxLayout;
    buttons->addWidget(attach);
    buttons->addWidget(m_files, 1);
    buttons->addWidget(m_clearFiles);
    buttons->addWidget(discard);
    buttons->addWidget(m_send);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->addLayout(form);
    layout->addWidget(m_text, 1);
    layout->addLayout(buttons);

    auto *send = new QAction(this);
    send->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Return), QKeySequence(Qt::CTRL | Qt::Key_Enter)});
    send->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    addAction(send);
    connect(send, &QAction::triggered, m_send, &QPushButton::click);
    connect(m_send, &QPushButton::clicked, this, &MailComposer::sendRequested);
    connect(discard, &QPushButton::clicked, this, &MailComposer::discardRequested);
    connect(m_clearFiles, &QPushButton::clicked, this, [this] {
        m_attachments.clear();
        showAttachments();
    });
    connect(attach, &QPushButton::clicked, this,
            [this] { addAttachments(QFileDialog::getOpenFileNames(this, tr("Joindre des fichiers"), QDir::homePath())); });
    showAttachments();
}

void MailComposer::setDraft(const MailDraft &draft)
{
    m_to->setText(draft.to);
    m_cc->setText(draft.cc);
    m_bcc->setText(draft.bcc);
    m_subject->setText(draft.subject);
    m_text->setPlainText(draft.text);   // curseur au début, au-dessus du texte cité
    m_attachments = draft.attachments;
    m_initial = draft;
    showAttachments();
    if (draft.to.isEmpty())
        m_to->setFocus();
    else
        m_text->setFocus();
}

MailDraft MailComposer::draft() const
{
    MailDraft draft = m_initial;   // garde les références de la réponse
    draft.to = m_to->text();
    draft.cc = m_cc->text();
    draft.bcc = m_bcc->text();
    draft.subject = m_subject->text();
    draft.text = m_text->toPlainText();
    draft.attachments = m_attachments;
    return draft;
}

bool MailComposer::isModified() const
{
    return !(draft() == m_initial);
}

void MailComposer::setSending(bool sending)
{
    setEnabled(!sending);
    m_send->setText(sending ? tr("Envoi…") : tr("Envoyer"));
}

void MailComposer::addAttachments(const QStringList &files)
{
    m_attachments += files;
    m_attachments.removeDuplicates();
    showAttachments();
}

void MailComposer::showAttachments()
{
    QStringList names;
    for (const QString &file : std::as_const(m_attachments))
        names << QFileInfo(file).fileName();
    m_files->setText(names.join(QStringLiteral(", ")));
    m_clearFiles->setVisible(!names.isEmpty());
}
