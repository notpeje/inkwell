#include "mail/MailReader.h"

#include "transfer/RemoteListing.h"
#include "ui/DetailHeader.h"

#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QVBoxLayout>

MailReader::MailReader(QWidget *parent)
    : QWidget(parent)
    , m_content(new QWidget(this))
    , m_notice(new QLabel(this))
    , m_header(new DetailHeader(m_content))
    , m_replyAll(new QPushButton(tr("À tous"), m_content))
    , m_attachments(new QPushButton(m_content))
    , m_text(new QPlainTextEdit(m_content))
{
    auto *reply = new QPushButton(tr("Répondre"), m_content);
    auto *unread = new QPushButton(tr("Non lu"), m_content);
    auto *remove = new QPushButton(tr("Supprimer"), m_content);
    reply->setToolTip(tr("Répondre (Ctrl+R)"));
    m_replyAll->setToolTip(tr("Répondre à tous (Ctrl+Maj+R)"));
    remove->setToolTip(tr("Mettre à la corbeille (Suppr)"));
    m_attachments->setMenu(new QMenu(m_attachments));
    auto *buttons = new QHBoxLayout;
    buttons->setContentsMargins(12, 0, 12, 0);
    for (QPushButton *button : {reply, m_replyAll, unread, remove}) {
        button->setFocusPolicy(Qt::TabFocus);
        buttons->addWidget(button);
    }
    buttons->addStretch(1);
    buttons->addWidget(m_attachments);

    m_text->setReadOnly(true);
    m_text->setFrameShape(QFrame::NoFrame);
    m_text->document()->setDocumentMargin(12);
    auto *layout = new QVBoxLayout(m_content);
    layout->setContentsMargins(0, 8, 0, 8);
    layout->addWidget(m_header);
    layout->addLayout(buttons);
    layout->addWidget(m_text, 1);

    m_notice->setAlignment(Qt::AlignCenter);
    m_notice->setWordWrap(true);
    m_notice->setTextFormat(Qt::PlainText);
    m_notice->setForegroundRole(QPalette::PlaceholderText);
    m_notice->setMargin(24);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(m_content, 1);
    outer->addWidget(m_notice, 1);

    connect(reply, &QPushButton::clicked, this, [this] { Q_EMIT replyRequested(false); });
    connect(m_replyAll, &QPushButton::clicked, this, [this] { Q_EMIT replyRequested(true); });
    connect(unread, &QPushButton::clicked, this, &MailReader::unreadRequested);
    connect(remove, &QPushButton::clicked, this, &MailReader::deleteRequested);
    showNotice({});
}

void MailReader::showMessage(const MimeMessage &message)
{
    m_message = message;
    m_hasMessage = true;
    const auto names = [](const QList<MailAddress> &list) {
        QStringList parts;
        for (const MailAddress &address : list)
            parts << address.display();   // adresse toujours visible : un nom se falsifie
        return parts.size() > 8 ? parts.first(8).join(QStringLiteral(", ")) + QStringLiteral("…") : parts.join(QStringLiteral(", "));
    };
    QString details = tr("De : %1").arg(names(message.from));
    if (!message.to.isEmpty())
        details += tr("\nÀ : %1").arg(names(message.to));
    if (!message.cc.isEmpty())
        details += tr("\nCopie : %1").arg(names(message.cc));
    if (message.date.isValid())
        details += QLatin1Char('\n') + QLocale().toString(message.date.toLocalTime(), QLocale::ShortFormat);
    m_header->setTexts(message.subject.isEmpty() ? tr("(sans objet)") : message.subject, details);
    m_replyAll->setVisible(message.to.size() + message.cc.size() > 1);
    m_text->setPlainText(message.text.isEmpty() ? tr("(message sans texte)") : message.text);

    QMenu *menu = m_attachments->menu();
    menu->clear();
    for (int i = 0; i < message.attachments.size(); ++i) {
        const MailAttachment &attachment = message.attachments.at(i);
        QString label = attachment.name;
        label.replace(QLatin1Char('&'), QLatin1String("&&"));
        menu->addAction(tr("%1 (%2)…").arg(label, RemoteListing::sizeText(attachment.data.size())), this,
                        [this, i] { saveAttachment(i); });
    }
    m_attachments->setText(tr("Pièces jointes (%1)").arg(message.attachments.size()));
    m_attachments->setVisible(!message.attachments.isEmpty());
    m_notice->hide();
    m_content->show();
}

void MailReader::showNotice(const QString &text)
{
    m_hasMessage = false;
    m_message = {};
    m_notice->setText(text);
    m_content->hide();
    m_notice->show();
}

QString MailReader::text() const
{
    return m_text->toPlainText();
}

QString MailReader::notice() const
{
    return m_hasMessage ? QString() : m_notice->text();
}

void MailReader::saveAttachment(int index)
{
    if (index >= m_message.attachments.size())
        return;
    const MailAttachment attachment = m_message.attachments.at(index);   // copie : le dialogue laisse vivre la fenêtre
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    const QString path = QFileDialog::getSaveFileName(this, tr("Enregistrer la pièce jointe"), QDir(dir).filePath(attachment.name));
    if (path.isEmpty())
        return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(attachment.data) != attachment.data.size() || !file.commit())
        Q_EMIT errorOccurred(tr("Pièce jointe"), file.errorString());
}
