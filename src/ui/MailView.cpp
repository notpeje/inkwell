#include "ui/MailView.h"

#include "mail/ImapClient.h"
#include "mail/MailListModel.h"
#include "mail/MimeMessage.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHideEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTimer>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

MailView::MailView(QWidget *parent)
    : QWidget(parent)
    , m_client(new ImapClient(this))
    , m_model(new MailListModel(this))
    , m_title(new QLabel(tr("Mails"), this))
    , m_summary(new QLabel(this))
    , m_folders(new QComboBox(this))
    , m_tree(new QTreeView(this))
    , m_text(new QPlainTextEdit(this))
    , m_showTimer(new QTimer(this))
{
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    // Textes venus du serveur ou des messages : jamais interprétés.
    m_title->setTextFormat(Qt::PlainText);
    m_summary->setTextFormat(Qt::PlainText);
    m_summary->setWordWrap(true);
    m_folders->setToolTip(tr("Dossier"));
    m_folders->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_folders->setMinimumContentsLength(14);
    auto *refreshButton = new QToolButton(this);
    refreshButton->setText(QStringLiteral("⟳"));
    refreshButton->setToolTip(tr("Relire le dossier"));
    refreshButton->setAutoRaise(true);
    auto *close = new QToolButton(this);
    close->setText(QStringLiteral("×"));
    close->setToolTip(tr("Fermer les mails"));
    close->setAutoRaise(true);

    auto *header = new QHBoxLayout;
    header->setContentsMargins(8, 6, 4, 6);
    auto *labels = new QVBoxLayout;
    labels->setSpacing(2);
    labels->addWidget(m_title);
    labels->addWidget(m_summary);
    header->addLayout(labels, 1);
    header->addWidget(m_folders, 0, Qt::AlignTop);
    header->addWidget(refreshButton, 0, Qt::AlignTop);
    header->addWidget(close, 0, Qt::AlignTop);

    m_tree->setModel(m_model);
    m_tree->setRootIsDecorated(false);
    m_tree->setItemsExpandable(false);
    m_tree->setAllColumnsShowFocus(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    QHeaderView *columns = m_tree->header();
    columns->setStretchLastSection(false);
    columns->setSectionResizeMode(MailListModel::SubjectColumn, QHeaderView::Stretch);
    const QFontMetrics fm(bold);
    columns->resizeSection(MailListModel::FromColumn, fm.horizontalAdvance(QStringLiteral("M")) * 12);
    columns->resizeSection(MailListModel::DateColumn, fm.horizontalAdvance(QStringLiteral("2026-12-13 00:00")) + 16);
    m_tree->installEventFilter(this);

    m_text->setReadOnly(true);
    m_text->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    m_text->setFrameShape(QFrame::NoFrame);
    m_text->setUndoRedoEnabled(false);
    m_text->document()->setDocumentMargin(10);
    m_text->installEventFilter(this);

    auto *split = new QSplitter(Qt::Vertical, this);
    split->addWidget(m_tree);
    split->addWidget(m_text);
    split->setChildrenCollapsible(false);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(header);
    layout->addWidget(split, 1);

    m_showTimer->setSingleShot(true);
    m_showTimer->setInterval(80);
    connect(m_showTimer, &QTimer::timeout, this, &MailView::showCurrent);
    connect(m_tree->selectionModel(), &QItemSelectionModel::currentChanged, m_showTimer, qOverload<>(&QTimer::start));
    connect(m_folders, &QComboBox::currentIndexChanged, this, &MailView::selectFolder);
    connect(refreshButton, &QToolButton::clicked, this, &MailView::refresh);
    connect(close, &QToolButton::clicked, this, &MailView::closeRequested);
    connect(m_client, &ImapClient::foldersListed, this, &MailView::onFolders);
    connect(m_client, &ImapClient::messagesListed, this, &MailView::onMessages);
    connect(m_client, &ImapClient::messageLoaded, this, &MailView::onMessage);
    connect(m_client, &ImapClient::failed, this, &MailView::onFailed);
}

void MailView::setTheme(const Theme &theme)
{
    QPalette pal = m_text->palette();
    pal.setColor(QPalette::Base, theme.background);
    pal.setColor(QPalette::Text, theme.foreground);
    pal.setColor(QPalette::Highlight, theme.selection);
    pal.setColor(QPalette::HighlightedText, theme.foreground);
    m_text->setPalette(pal);
}

void MailView::setSettings(const MailSettings &settings)
{
    if (settings == m_settings)
        return;
    m_settings = settings;
    m_folder.clear();   // un autre compte n'a pas les mêmes dossiers
    m_title->setText(settings.user.isEmpty() ? tr("Mails") : tr("Mails — %1").arg(settings.user));
    if (isVisible())
        open();
}

void MailView::open()
{
    clear();
    m_summary->setText(tr("Connexion à %1…").arg(m_settings.host));
    m_client->open(m_settings);
}

void MailView::clear()
{
    m_showTimer->stop();
    const QSignalBlocker blocker(m_folders);
    m_folders->clear();
    m_model->setMessages({});
    m_text->clear();
    m_shownUid = 0;
}

QString MailView::summary() const
{
    return m_summary->text();
}

void MailView::focusList()
{
    m_tree->setFocus(Qt::ShortcutFocusReason);
}

void MailView::refresh()
{
    // Sans liste de dossiers (connexion échouée) : tout reprendre.
    if (m_folders->count() == 0)
        open();
    else
        selectFolder(m_folders->currentIndex());
}

void MailView::onFolders(const QList<MailFolder> &folders)
{
    int current = -1;
    {
        const QSignalBlocker blocker(m_folders);
        m_folders->clear();
        int inbox = -1;
        for (const MailFolder &folder : folders) {
            if (!folder.selectable)
                continue;
            const int index = m_folders->count();
            m_folders->addItem(folder.name, folder.rawName);
            if (folder.rawName == m_folder)
                current = index;
            if (folder.rawName.compare("INBOX", Qt::CaseInsensitive) == 0)
                inbox = index;
        }
        if (current < 0)
            current = inbox >= 0 ? inbox : m_folders->count() > 0 ? 0 : -1;
        m_folders->setCurrentIndex(current);
    }
    if (current < 0)
        m_summary->setText(tr("Aucun dossier"));
    else
        selectFolder(current);
}

void MailView::selectFolder(int index)
{
    if (index < 0)
        return;
    const QByteArray folder = m_folders->itemData(index).toByteArray();
    if (folder != m_folder || m_model->rowCount() == 0) {
        m_showTimer->stop();
        m_model->setMessages({});
        m_text->clear();
        m_shownUid = 0;
    }
    m_folder = folder;
    m_summary->setText(tr("Lecture de %1…").arg(m_folders->itemText(index)));
    m_client->selectFolder(folder);
}

void MailView::onMessages(const QByteArray &rawFolder, const QList<MailHeader> &messages, int total)
{
    if (rawFolder != m_folder)
        return;
    // La sélection suit son message d'une lecture à l'autre.
    const quint32 selected = m_tree->currentIndex().data(MailListModel::UidRole).toUInt();
    m_model->setMessages(messages);
    if (const int row = m_model->rowOf(selected); selected != 0 && row >= 0) {
        m_tree->setCurrentIndex(m_model->index(row, 0));
    } else {
        m_text->clear();
        m_shownUid = 0;
    }
    if (messages.isEmpty())
        m_summary->setText(tr("Aucun message"));
    else if (total > messages.size())
        m_summary->setText(tr("%1 messages les plus récents sur %2").arg(messages.size()).arg(total));
    else
        m_summary->setText(total == 1 ? tr("1 message") : tr("%1 messages").arg(total));
}

void MailView::showCurrent()
{
    const quint32 uid = m_tree->currentIndex().data(MailListModel::UidRole).toUInt();
    if (uid == 0 || uid == m_shownUid)
        return;
    m_shownUid = uid;
    m_text->setPlainText(tr("Lecture du message…"));
    m_client->fetchMessage(uid);
}

void MailView::onMessage(quint32 uid, const QByteArray &raw, bool truncated)
{
    if (uid != m_shownUid)
        return;   // une autre ligne a été choisie entre-temps
    const MimeMessage message = MimeMessage::parse(raw);
    QStringList lines;
    lines << tr("De : %1").arg(message.from) << tr("À : %1").arg(message.to)
          << tr("Objet : %1").arg(message.subject)
          << tr("Date : %1").arg(MailListModel::formatDate(message.date));
    if (!message.attachments.isEmpty())
        lines << tr("Pièces jointes : %1").arg(message.attachments.join(QStringLiteral(", ")));
    if (message.fromHtml)
        lines << tr("[Message HTML converti en texte]");
    if (truncated)
        lines << tr("[Message trop gros : seuls les 2 premiers Mo sont lus]");
    lines << QString() << message.text;
    m_text->setPlainText(lines.join(QLatin1Char('\n')));
}

void MailView::onFailed(const QString &error)
{
    m_summary->setText(error);
    // Message demandé et non reçu : la même ligne peut être redemandée.
    if (m_shownUid != 0) {
        m_shownUid = 0;
        m_text->setPlainText(error);
    }
}

void MailView::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    if (event->spontaneous())
        return;   // fenêtre réduite : la page reste ouverte
    m_client->close();
    clear();
}

bool MailView::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == m_tree || watched == m_text)
        && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        auto *key = static_cast<QKeyEvent *>(event);
        // ctrl-c et ctrl-a restent au texte (pas aux commandes de l'éditeur).
        if (watched == m_text && event->type() == QEvent::ShortcutOverride
            && key->modifiers() == Qt::ControlModifier && (key->key() == Qt::Key_C || key->key() == Qt::Key_A)) {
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
