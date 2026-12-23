#include "mail/MailSpace.h"

#include "config/Config.h"
#include "mail/MailComposer.h"
#include "mail/MailDelegate.h"
#include "mail/MailListModel.h"
#include "mail/MailReader.h"
#include "mail/MailSender.h"
#include "transfer/RemoteListing.h"
#include "ui/MenuButton.h"
#include "ui/RoundedPanel.h"

#include <QAction>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace {

constexpr int PageSize = 200;                 // messages chargés à la fois
constexpr int PollInterval = 5 * 60 * 1000;   // ms

} // namespace

MailSpace::MailSpace(QMenu *menu, QWidget *parent)
    : AppSpace(menu, parent)
    , m_write(new QPushButton(tr("Écrire"), this))
    , m_refresh(new QPushButton(tr("Relever"), this))
    , m_status(new QLabel(this))
    , m_folders(new QListWidget(this))
    , m_filter(new QLineEdit(this))
    , m_list(new QListView(this))
    , m_older(new QPushButton(tr("Messages plus anciens"), this))
    , m_model(new MailListModel(this))
    , m_right(new QStackedWidget(this))
    , m_reader(new MailReader(m_right))
    , m_composer(new MailComposer(m_right))
    , m_client(new ImapClient(this))
    , m_sender(new MailSender(this))
    , m_poll(new QTimer(this))
    , m_limit(PageSize)
{
    m_confirm = [this](const QString &question) {
        QMessageBox box(QMessageBox::Question, tr("Mail"), question, QMessageBox::Yes | QMessageBox::Cancel, this);
        box.setTextFormat(Qt::PlainText);
        box.setDefaultButton(QMessageBox::Cancel);
        return box.exec() == QMessageBox::Yes;
    };

    auto *header = new QWidget(this);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(8, 8, 12, 8);
    auto *settings = new QPushButton(tr("Mon compte…"), header);
    m_write->setToolTip(tr("Nouveau message (Ctrl+N)"));
    m_refresh->setToolTip(tr("Relire le dossier (F5)"));
    m_status->setTextFormat(Qt::PlainText);
    m_status->setForegroundRole(QPalette::PlaceholderText);
    m_status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    headerLayout->addWidget(menuButton());
    headerLayout->addWidget(m_write);
    headerLayout->addWidget(m_refresh);
    headerLayout->addWidget(m_status, 1);
    headerLayout->addWidget(settings);

    m_folders->setFrameShape(QFrame::NoFrame);
    auto *foldersPanel = new QWidget(this);
    auto *foldersLayout = new QVBoxLayout(foldersPanel);
    foldersLayout->setContentsMargins(8, 10, 8, 10);
    foldersLayout->addWidget(m_folders);

    m_filter->setPlaceholderText(tr("Filtrer : expéditeur, objet"));
    m_filter->setClearButtonEnabled(true);
    m_list->setModel(m_model);
    m_list->setItemDelegate(new MailDelegate(m_list));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setUniformItemSizes(true);
    m_list->setMouseTracking(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_older->hide();
    auto *listPanel = new QWidget(this);
    auto *listLayout = new QVBoxLayout(listPanel);
    listLayout->setContentsMargins(8, 10, 8, 10);
    listLayout->addWidget(m_filter);
    listLayout->addWidget(m_list, 1);
    listLayout->addWidget(m_older);

    m_right->addWidget(m_reader);
    m_right->addWidget(m_composer);
    auto *body = new QSplitter(Qt::Horizontal, this);
    body->addWidget(foldersPanel);
    body->addWidget(listPanel);
    body->addWidget(m_right);
    body->setStretchFactor(2, 1);
    body->setSizes({180, 340, 640});
    body->setHandleWidth(RoundedPanel::Gap);
    body->setChildrenCollapsible(false);
    for (QWidget *panel : {header, foldersPanel, listPanel, static_cast<QWidget *>(m_right)})
        RoundedPanel::install(panel);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(RoundedPanel::Gap, RoundedPanel::Gap, RoundedPanel::Gap, 0);
    layout->setSpacing(RoundedPanel::Gap);
    layout->addWidget(header);
    layout->addWidget(body, 1);

    // Raccourcis de l'appli ; ceux de l'éditeur sont désactivés tant qu'elle est affichée.
    const auto shortcut = [](QWidget *owner, const QKeySequence &keys, const std::function<void()> &run) {
        auto *action = new QAction(owner);
        action->setShortcut(keys);
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        owner->addAction(action);
        connect(action, &QAction::triggered, owner, run);
    };
    shortcut(this, Qt::CTRL | Qt::Key_N, [this] { write(); });
    shortcut(this, Qt::CTRL | Qt::Key_R, [this] { reply(false); });
    shortcut(this, Qt::CTRL | Qt::SHIFT | Qt::Key_R, [this] { reply(true); });
    shortcut(this, Qt::Key_F5, [this] { refresh(); });
    shortcut(m_list, Qt::Key_Delete, [this] { deleteCurrent(); });

    connect(settings, &QPushButton::clicked, this, [this] { Q_EMIT settingsRequested(QStringLiteral("mail")); });
    connect(m_write, &QPushButton::clicked, this, &MailSpace::write);
    connect(m_refresh, &QPushButton::clicked, this, &MailSpace::refresh);
    connect(m_folders, &QListWidget::currentRowChanged, this, &MailSpace::openFolder);
    connect(m_filter, &QLineEdit::textChanged, m_model, &MailListModel::setFilter);
    connect(m_list->selectionModel(), &QItemSelectionModel::currentChanged, this, &MailSpace::openMessage);
    connect(m_older, &QPushButton::clicked, this, [this] {
        m_limit += PageSize;
        refresh();
    });
    connect(m_reader, &MailReader::replyRequested, this, &MailSpace::reply);
    connect(m_reader, &MailReader::unreadRequested, this, &MailSpace::markCurrentUnread);
    connect(m_reader, &MailReader::deleteRequested, this, &MailSpace::deleteCurrent);
    connect(m_reader, &MailReader::errorOccurred, this, &AppSpace::errorOccurred);
    connect(m_composer, &MailComposer::sendRequested, this, &MailSpace::sendDraft);
    connect(m_composer, &MailComposer::discardRequested, this, &MailSpace::discardDraft);
    connect(m_sender, &MailSender::sent, this, &MailSpace::onSent);
    connect(m_sender, &MailSender::failed, this, [this](const QString &error) {
        m_outgoing.clear();
        m_composer->setSending(false);
        Q_EMIT errorOccurred(tr("Message non envoyé"), tr("%1\n\nTon texte est toujours là.").arg(error));
    });
    m_poll->setInterval(PollInterval);
    connect(m_poll, &QTimer::timeout, this, [this] {
        // Pas pendant une lecture dans un autre dossier : seule la boîte de réception compte.
        if (currentRole() == MailFolder::Role::Inbox && !m_client->isBusy())
            refresh();
    });
    connectClient();
}

void MailSpace::connectClient()
{
    connect(m_client, &ImapClient::stateChanged, this, [this] { updateStatus(); });
    connect(m_client, &ImapClient::foldersListed, this, &MailSpace::showFolders);
    connect(m_client, &ImapClient::messagesListed, this, &MailSpace::showMessages);
    connect(m_client, &ImapClient::messageFetched, this, [this](quint32 uid, const QByteArray &raw) {
        if (uid != m_wanted)
            return;
        m_opened = uid;
        m_reader->showMessage(MimeMessage::parse(raw));
        const int row = m_model->rowOf(uid);
        if (row >= 0 && !m_model->message(row).seen) {
            m_client->markSeen(uid, true);
            m_model->setSeen(uid, true);
            updateBadge();
        }
    });
    connect(m_client, &ImapClient::removed, this, [this](quint32 uid) {
        // La vue passe d'elle-même au message voisin.
        m_model->remove(uid);
        updateBadge();
        if (m_model->rowCount() == 0)
            m_reader->showNotice(tr("Aucun message"));
    });
    connect(m_client, &ImapClient::commandFailed, this, [this](const QString &error) {
        Q_EMIT message(tr("Mail : %1").arg(error));
        if (m_wanted != m_opened)
            m_reader->showNotice(error);
    });
    connect(m_client, &ImapClient::failed, this, [this](const QString &error) {
        updateStatus(tr("Déconnecté : %1").arg(error));
        // Ce qui est affiché reste lisible ; « Relever » reconnecte.
        if (!m_reader->hasMessage())
            m_reader->showNotice(tr("Connexion impossible : %1\n\n« Relever » pour réessayer.").arg(error));
        Q_EMIT message(tr("Mail : %1").arg(error));
    });
}

QString MailSpace::title() const
{
    return m_settings.address.isEmpty() ? tr("Mail") : tr("%1 — Mail").arg(m_settings.address);
}

void MailSpace::applySettings(const Config &config, const Theme &)
{
    if (config.mail() == m_settings && m_settings.canRead())
        return;
    m_settings = config.mail();
    m_client->close();
    m_poll->stop();
    m_wanted = m_opened = 0;
    m_folder.clear();
    m_folderList.clear();
    {
        const QSignalBlocker blocker(m_folders);
        m_folders->clear();
    }
    m_model->setMessages({}, false);
    updateBadge();
    updateStatus();
    m_reader->showNotice(m_settings.canRead()
                             ? QString()
                             : tr("Aucun compte pour l'instant.\n« Mon compte… » ouvre config.json au bon endroit."));
    if (isVisible() && m_settings.canRead())
        refresh();
}

void MailSpace::showEvent(QShowEvent *event)
{
    AppSpace::showEvent(event);
    if (!m_client->isOpen() && m_settings.canRead())
        refresh();
}

void MailSpace::focusMain()
{
    if (isWriting())
        m_composer->setFocus(Qt::OtherFocusReason);
    else
        m_list->setFocus(Qt::OtherFocusReason);
}

bool MailSpace::prepareClose()
{
    if (m_sender->isSending() && !m_confirm(tr("Un message est en cours d'envoi. Quitter quand même ?")))
        return false;
    if (!m_sender->isSending() && isWriting() && m_composer->isModified()
        && !m_confirm(tr("Un message n'est pas envoyé. L'abandonner et quitter ?")))
        return false;
    return true;
}

void MailSpace::updateStatus(const QString &text)
{
    m_refresh->setEnabled(m_settings.canRead());
    m_write->setEnabled(m_settings.canSend());
    if (!text.isEmpty())
        m_status->setText(text);
    else if (!m_client->isOpen())
        m_status->setText(m_settings.address);
    else if (!m_client->isReady())
        m_status->setText(tr("Connexion à %1…").arg(m_settings.imapHost));
    else
        m_status->setText(m_client->isBusy() ? tr("%1 — en cours…").arg(m_settings.address) : m_settings.address);
}

void MailSpace::updateBadge()
{
    if (currentRole() == MailFolder::Role::Inbox || m_folderList.isEmpty())
        Q_EMIT badgeChanged(m_model->unreadCount());
}

// --- Dossiers et messages ------------------------------------------------------------

const MailFolder *MailSpace::folderWithRole(MailFolder::Role role) const
{
    for (const MailFolder &folder : m_folderList) {
        if (folder.role == role)
            return &folder;
    }
    return nullptr;
}

MailFolder::Role MailSpace::currentRole() const
{
    for (const MailFolder &folder : m_folderList) {
        if (folder.path == m_folder)
            return folder.role;
    }
    return MailFolder::Role::Other;
}

void MailSpace::refresh()
{
    if (!m_settings.canRead())
        return;
    if (!m_client->isOpen()) {
        if (!m_reader->hasMessage())
            m_reader->showNotice(tr("Connexion…"));
        m_client->open(m_settings);   // puis showFolders
        m_poll->start();
    } else if (m_client->isReady() && !m_folder.isEmpty()) {
        m_client->list(m_folder, m_limit);
    }
}

void MailSpace::showFolders(const QList<MailFolder> &folders)
{
    m_folderList.clear();
    for (const MailFolder &folder : folders) {
        if (folder.selectable)
            m_folderList << folder;
    }
    int row = 0;
    {
        const QSignalBlocker blocker(m_folders);
        m_folders->clear();
        for (int i = 0; i < m_folderList.size(); ++i) {
            m_folders->addItem(m_folderList.at(i).name);
            m_folders->item(i)->setSizeHint({0, m_folders->fontMetrics().height() + 12});
            if (m_folderList.at(i).path == m_folder)   // reconnexion : même dossier
                row = i;
        }
        m_folders->setCurrentRow(row);
    }
    if (row < m_folderList.size() && m_folderList.at(row).path == m_folder)
        refresh();
    else
        openFolder(row);
}

void MailSpace::openFolder(int row)
{
    if (row < 0 || row >= m_folderList.size())
        return;
    m_folder = m_folderList.at(row).path;
    m_limit = PageSize;
    m_wanted = m_opened = 0;
    m_older->hide();
    m_model->setMessages({}, false);
    m_reader->showNotice(tr("Lecture de « %1 »…").arg(m_folderList.at(row).name));
    if (m_client->isReady())
        m_client->list(m_folder, m_limit);
    else
        refresh();
}

void MailSpace::showMessages(const QByteArray &folder, const QList<MailSummary> &messages, int total)
{
    if (folder != m_folder)
        return;
    const auto role = currentRole();
    const quint32 kept = m_wanted;
    {
        // Relecture : la sélection revient sans recharger le message.
        const QSignalBlocker blocker(m_list->selectionModel());
        m_model->setMessages(messages, role == MailFolder::Role::Sent || role == MailFolder::Role::Drafts);
        if (const int row = m_model->rowOf(kept); kept != 0 && row >= 0)
            m_list->setCurrentIndex(m_model->index(row));
    }
    m_list->viewport()->update();
    m_older->setVisible(total > m_limit);
    updateBadge();
    if (!m_reader->hasMessage() && kept == 0)
        m_reader->showNotice(messages.isEmpty() ? tr("Aucun message") : tr("Choisis un message"));
}

void MailSpace::openMessage(const QModelIndex &index)
{
    if (!index.isValid())
        return;
    const MailSummary summary = m_model->message(index.row());
    m_wanted = summary.uid;
    if (summary.size > ImapClient::MaxMessage) {
        m_reader->showNotice(tr("Message trop lourd pour être ouvert ici (%1)").arg(RemoteListing::sizeText(summary.size)));
        return;
    }
    if (!m_client->isReady()) {
        m_reader->showNotice(tr("Déconnecté. « Relever » pour se reconnecter."));
        return;
    }
    m_reader->showNotice(tr("Lecture…"));
    m_client->fetch(summary.uid);
}

void MailSpace::markCurrentUnread()
{
    if (!m_reader->hasMessage() || !m_client->isReady())
        return;
    m_client->markSeen(m_opened, false);
    m_model->setSeen(m_opened, false);
    updateBadge();
}

void MailSpace::deleteCurrent()
{
    const QModelIndex index = m_list->currentIndex();
    if (!index.isValid() || !m_client->isReady())
        return;
    const MailFolder *trash = folderWithRole(MailFolder::Role::Trash);
    if (!trash)
        Q_EMIT message(tr("Corbeille introuvable sur le serveur : rien n'est supprimé"));
    else if (trash->path == m_folder)
        Q_EMIT message(tr("Ce message est déjà dans la corbeille ; le serveur la vide lui-même"));
    else
        m_client->move(m_model->message(index.row()).uid, trash->path);
}

// --- Écrire ---------------------------------------------------------------------------

bool MailSpace::isWriting() const
{
    return m_right->currentWidget() == m_composer;
}

bool MailSpace::discardDraft()
{
    if (m_sender->isSending())
        return false;
    if (isWriting() && m_composer->isModified() && !m_confirm(tr("Abandonner ce message ?")))
        return false;
    m_right->setCurrentWidget(m_reader);
    return true;
}

void MailSpace::startWriting(const MailDraft &draft)
{
    if (!m_settings.canSend()) {
        Q_EMIT message(tr("Envoi non réglé : address et smtpHost dans la section « mail » de config.json"));
        return;
    }
    if (isWriting() && !discardDraft())
        return;
    m_right->setCurrentWidget(m_composer);
    m_composer->setDraft(draft);
}

void MailSpace::write()
{
    m_replyUid = 0;
    startWriting({});
}

void MailSpace::reply(bool all)
{
    if (isWriting() || !m_reader->hasMessage())
        return;
    m_replyUid = m_opened;
    m_replyFolder = m_folder;
    startWriting(MailBuilder::reply(m_reader->message(), all, m_settings.address));
}

void MailSpace::sendDraft()
{
    if (!isWriting() || m_sender->isSending())
        return;
    const MailDraft draft = m_composer->draft();
    const MailBuilder::Result result = MailBuilder::build(draft, {m_settings.name, m_settings.address});
    if (!result.error.isEmpty()) {
        Q_EMIT errorOccurred(tr("Message non envoyé"), result.error);
        return;
    }
    if (draft.subject.trimmed().isEmpty() && !m_confirm(tr("Envoyer sans objet ?")))
        return;
    m_outgoing = result.data;
    m_composer->setSending(true);
    m_sender->send(m_settings, result.recipients, result.data);
}

void MailSpace::onSent()
{
    m_composer->setSending(false);
    m_right->setCurrentWidget(m_reader);
    Q_EMIT message(tr("Message envoyé"));
    const QByteArray sent = std::exchange(m_outgoing, {});
    if (!m_client->isReady()) {
        Q_EMIT message(tr("Message envoyé, mais pas copié dans les envoyés : boîte déconnectée"));
        return;
    }
    // Gmail range lui-même une copie des messages envoyés.
    const bool gmail = m_settings.smtpHost.endsWith(QLatin1String("gmail.com"), Qt::CaseInsensitive);
    if (const MailFolder *folder = folderWithRole(MailFolder::Role::Sent); folder && !gmail)
        m_client->append(folder->path, sent);
    if (m_replyUid != 0 && m_replyFolder == m_folder) {
        m_client->markAnswered(m_replyUid);
        m_model->setAnswered(m_replyUid);
    }
    m_replyUid = 0;
}
