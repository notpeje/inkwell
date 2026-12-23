#include "transfer/TransferSpace.h"

#include "config/Config.h"
#include "project/FileIconProvider.h"
#include "net/CurlCommand.h"
#include "transfer/RemoteListing.h"
#include "transfer/FilePane.h"
#include "transfer/RemoteModel.h"
#include "transfer/TransferQueue.h"
#include "ui/MenuButton.h"
#include "ui/RoundedPanel.h"

#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTreeView>
#include <QVBoxLayout>

namespace {

// Fichiers d'ici, avec les mêmes titres et les mêmes tailles que ceux du serveur.
class LocalModel : public QFileSystemModel
{
public:
    using QFileSystemModel::QFileSystemModel;

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
            return QFileSystemModel::headerData(section, orientation, role == Qt::DecorationRole ? Qt::UserRole : role);
        return section == 0 ? TransferSpace::tr("Nom") : section == 1 ? TransferSpace::tr("Taille") : TransferSpace::tr("Date");
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (index.column() == 1 && role == Qt::DisplayRole)
            return isDir(index) ? QString() : RemoteListing::sizeText(size(index));
        return QFileSystemModel::data(index, role);
    }
};

} // namespace

TransferSpace::TransferSpace(QMenu *menu, QWidget *parent)
    : AppSpace(menu, parent)
    , m_servers(new QComboBox(this))
    , m_connect(new QPushButton(tr("Se connecter"), this))
    , m_status(new QLabel(this))
    , m_local(new FilePane(tr("Ici"), this))
    , m_remote(new FilePane(tr("Serveur"), this))
    , m_icons(std::make_unique<FileIconProvider>())
    , m_localModel(std::make_unique<LocalModel>())
    , m_remoteModel(new RemoteModel(this))
    , m_queue(new TransferQueue(this))
    , m_queueView(new QTreeView(this))
    , m_upload(new QPushButton(tr("Envoyer →"), this))
    , m_download(new QPushButton(tr("← Recevoir"), this))
    , m_cancel(new QPushButton(tr("Tout arrêter"), this))
    , m_retry(new QPushButton(tr("Réessayer les échecs"), this))
    , m_clear(new QPushButton(tr("Effacer les terminés"), this))
    , m_curl(new CurlCommand(this))
{
    m_confirm = [this](const QString &question) {
        QMessageBox box(QMessageBox::Question, tr("Transferts"), question, QMessageBox::Yes | QMessageBox::Cancel, this);
        box.setTextFormat(Qt::PlainText);   // noms venus du serveur
        box.setDefaultButton(QMessageBox::Cancel);
        return box.exec() == QMessageBox::Yes;
    };
    m_askName = [this](const QString &title, const QString &initial) {
        return QInputDialog::getText(this, title, tr("Nom :"), QLineEdit::Normal, initial).trimmed();
    };

    // En-tête : menu, serveur, connexion.
    auto *header = new QWidget(this);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(8, 8, 12, 8);
    auto *settings = new QPushButton(tr("Mes serveurs…"), header);
    m_servers->setMinimumWidth(200);
    m_status->setTextFormat(Qt::PlainText);
    m_status->setForegroundRole(QPalette::PlaceholderText);
    m_status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    headerLayout->addWidget(menuButton());
    headerLayout->addWidget(m_servers);
    headerLayout->addWidget(m_connect);
    headerLayout->addWidget(m_status, 1);
    headerLayout->addWidget(settings);

    m_local->addButton(m_upload);
    m_remote->addButton(m_download);
    // Dossiers en tête : QFileSystemModel le fait de lui-même hors macOS.
    m_localModel->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
    m_localModel->setIconProvider(m_icons.get());
    m_localModel->setRootPath(QString());
    m_local->view()->setModel(m_localModel.get());
    m_local->view()->hideColumn(2);   // type
    m_local->view()->setColumnWidth(0, 260);
    m_remote->view()->setModel(m_remoteModel);
    m_remote->view()->setColumnWidth(0, 260);
    auto *panes = new QSplitter(Qt::Horizontal, this);
    panes->addWidget(m_local);
    panes->addWidget(m_remote);
    panes->setSizes({500, 500});

    auto *queuePanel = new QWidget(this);
    auto *queueLayout = new QVBoxLayout(queuePanel);
    queueLayout->setContentsMargins(12, 10, 12, 10);
    auto *queueHeader = new QHBoxLayout;
    auto *queueTitle = new QLabel(tr("File des transferts"), queuePanel);
    QFont bold = queueTitle->font();
    bold.setBold(true);
    queueTitle->setFont(bold);
    queueHeader->addWidget(queueTitle, 1);
    for (QPushButton *button : {m_cancel, m_retry, m_clear})
        queueHeader->addWidget(button);
    m_queueView->setModel(m_queue);
    m_queueView->setRootIsDecorated(false);
    m_queueView->setUniformRowHeights(true);
    m_queueView->setFrameShape(QFrame::NoFrame);
    m_queueView->setColumnWidth(0, 320);
    m_queueView->setColumnWidth(1, 220);
    queueLayout->addLayout(queueHeader);
    queueLayout->addWidget(m_queueView, 1);

    auto *body = new QSplitter(Qt::Vertical, this);
    body->addWidget(panes);
    body->addWidget(queuePanel);
    body->setStretchFactor(0, 1);
    body->setSizes({520, 170});
    for (QSplitter *splitter : {panes, body}) {
        splitter->setHandleWidth(RoundedPanel::Gap);
        splitter->setChildrenCollapsible(false);
    }
    for (QWidget *panel : {header, static_cast<QWidget *>(m_local), static_cast<QWidget *>(m_remote), queuePanel})
        RoundedPanel::install(panel);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(RoundedPanel::Gap, RoundedPanel::Gap, RoundedPanel::Gap, 0);
    layout->setSpacing(RoundedPanel::Gap);
    layout->addWidget(header);
    layout->addWidget(body, 1);

    connect(settings, &QPushButton::clicked, this, [this] { Q_EMIT settingsRequested(QStringLiteral("servers")); });
    connect(m_connect, &QPushButton::clicked, this, &TransferSpace::toggleConnection);
    // Connexion en cours comprise : elle aboutirait à un autre serveur que celui de la liste.
    connect(m_servers, &QComboBox::currentIndexChanged, this, &TransferSpace::disconnectServer);
    connect(m_upload, &QPushButton::clicked, this, &TransferSpace::uploadSelection);
    connect(m_download, &QPushButton::clicked, this, &TransferSpace::downloadSelection);
    connect(m_cancel, &QPushButton::clicked, m_queue, &TransferQueue::cancelAll);
    connect(m_retry, &QPushButton::clicked, m_queue, &TransferQueue::retryFailed);
    connect(m_clear, &QPushButton::clicked, m_queue, &TransferQueue::clearFinished);

    connect(m_local, &FilePane::upRequested, this, [this] { setLocalDir(QFileInfo(m_local->path()).absolutePath()); });
    connect(m_local, &FilePane::pathEntered, this, &TransferSpace::setLocalDir);
    connect(m_local, &FilePane::refreshRequested, this, [this] { setLocalDir(m_local->path()); });
    connect(m_local, &FilePane::activated, this, [this](const QModelIndex &index) {
        const QString path = localFile(index);
        if (QFileInfo(path).isDir())
            setLocalDir(path);
        else
            Q_EMIT openFileRequested(path);
    });
    connect(m_remote, &FilePane::upRequested, this,
            [this] { openRemoteDir(RemoteListing::parentPath(m_remote->path())); });
    connect(m_remote, &FilePane::pathEntered, this, &TransferSpace::openRemoteDir);
    connect(m_remote, &FilePane::refreshRequested, this, &TransferSpace::refreshRemote);
    connect(m_remote, &FilePane::activated, this, [this](const QModelIndex &index) {
        const RemoteEntry entry = m_remoteModel->entry(index.row());
        if (entry.type == RemoteEntry::Type::File)
            editRemote(index.row());
        else if (entry.usable)
            openRemoteDir(RemoteListing::join(m_remote->path(), entry.name));
    });
    for (const bool remote : {false, true}) {
        FilePane *pane = remote ? m_remote : m_local;
        connect(pane, &FilePane::renameRequested, this, [this, remote] { renameSelected(remote); });
        connect(pane, &FilePane::removeRequested, this, [this, remote] { removeSelected(remote); });
        connect(pane, &FilePane::menuRequested, this, [this, remote](const QPoint &pos) { showMenu(remote, pos); });
    }

    connect(m_curl, &CurlCommand::finished, this, [this](int code, const QByteArray &output, const QString &error) {
        const auto done = std::exchange(m_done, {});
        updateButtons();
        if (code == 0) {
            m_status->clear();
            if (done)
                done(output);
            return;
        }
        // Le nom du serveur n'est pas encore dans known_hosts, ou sa clé a changé.
        const QString text = code == 60 && m_site.settings().protocol == ServerSettings::Protocol::Sftp
            ? tr("%1. Pour l'accepter, tape une fois dans un terminal : %2").arg(error, m_site.sshCommand())
            : error;
        m_status->setText(text);
        if (!m_connected)
            m_remote->setPlaceholder(tr("Connexion impossible : %1").arg(text));
        Q_EMIT message(tr("%1 : %2").arg(m_site.settings().name, text));
    });
    connect(m_queue, &TransferQueue::changed, this, &TransferSpace::updateButtons);
    connect(m_queue, &TransferQueue::full, this, [this](qsizetype skipped) {
        Q_EMIT message(tr("File pleine (%1 transferts au plus) : %2 laissé(s) de côté").arg(TransferQueue::MaxJobs).arg(skipped));
    });
    connect(m_queue, &TransferQueue::idle, this, &TransferSpace::refreshRemote);
    connect(m_queue, &TransferQueue::downloaded, this, [this](const QString &local) {
        const auto it = m_edited.find(local);
        if (it != m_edited.end() && !it->opened) {
            it->opened = true;
            Q_EMIT openFileRequested(local);
        }
    });
    connect(m_queue, &TransferQueue::uploaded, this, [this](const QString &local, const QString &remote) {
        const auto it = m_edited.find(local);
        if (it == m_edited.end())
            return;
        // Enregistré de nouveau pendant l'envoi : la dernière version attend encore.
        it->unsent = m_queue->isUploadWaiting(local);
        Q_EMIT message(tr("Renvoyé au serveur : %1").arg(remote));
    });
    connect(m_queue, &TransferQueue::uploadFailed, this, [this](const QString &local, const QString &error) {
        if (m_edited.contains(local))
            Q_EMIT message(tr("« %1 » n'a pas été renvoyé au serveur : %2").arg(QFileInfo(local).fileName(), error));
    });

    setLocalDir(QDir::homePath());
    disconnectServer();
}

TransferSpace::~TransferSpace() = default;

QString TransferSpace::title() const
{
    return m_connected ? tr("%1 — Transferts").arg(m_site.settings().name) : tr("Transferts");
}

void TransferSpace::applySettings(const Config &config, const Theme &)
{
    if (config.servers() == m_settings && m_servers->count() == m_settings.size() && !m_settings.isEmpty())
        return;
    const QString current = m_servers->currentText();
    m_settings = config.servers();
    if (m_connected && !m_settings.contains(m_site.settings()))
        disconnectServer();
    {
        const QSignalBlocker blocker(m_servers);
        m_servers->clear();
        for (const ServerSettings &server : std::as_const(m_settings))
            m_servers->addItem(server.name);
        m_servers->setCurrentIndex(qMax(0, m_servers->findText(current)));
    }
    if (!m_connected)
        disconnectServer();   // message d'accueil à jour
}

bool TransferSpace::prepareClose()
{
    const QStringList unsent = unsentFiles();
    if (!m_queue->isActive() && unsent.isEmpty())
        return true;
    QString question = m_queue->isActive() ? tr("Des transferts sont en cours. Les arrêter et quitter ?") : tr("Quitter ?");
    if (!unsent.isEmpty())   // leur seule copie est dans le dossier temporaire, effacé en quittant
        question += tr("\n\nCes fichiers modifiés n'ont pas été renvoyés au serveur, leurs modifications seront perdues :\n%1")
                        .arg(unsent.first(qMin<qsizetype>(unsent.size(), 10)).join(QLatin1Char('\n')));
    if (!m_confirm(question))
        return false;
    m_queue->cancelAll();
    return true;
}

QStringList TransferSpace::unsentFiles() const
{
    QStringList files;
    for (const Edited &edited : m_edited) {
        if (edited.unsent)
            files << edited.remote;
    }
    files.sort();
    return files;
}

void TransferSpace::focusMain()
{
    if (m_connected)
        m_remote->view()->setFocus(Qt::OtherFocusReason);
    else
        m_connect->setFocus(Qt::OtherFocusReason);
}

void TransferSpace::updateButtons()
{
    const bool busy = m_curl->isRunning();
    m_connect->setText(m_connected ? tr("Se déconnecter") : busy ? tr("Annuler") : tr("Se connecter"));
    m_connect->setEnabled(!m_settings.isEmpty());
    m_upload->setEnabled(m_connected);
    m_download->setEnabled(m_connected);
    m_cancel->setEnabled(m_queue->isActive());
    m_retry->setEnabled(m_queue->count(TransferQueue::State::Failed) + m_queue->count(TransferQueue::State::Cancelled) > 0);
    m_clear->setEnabled(m_queue->rowCount() > 0);
}

// --- Serveur --------------------------------------------------------------------

void TransferSpace::run(const QByteArray &config, std::function<void(const QByteArray &)> done)
{
    if (m_curl->isRunning()) {
        Q_EMIT message(tr("Le serveur répond encore à la demande précédente"));
        return;
    }
    m_done = std::move(done);
    m_status->setText(tr("En cours…"));
    m_curl->start(config);
    updateButtons();
}

void TransferSpace::toggleConnection()
{
    if (m_connected || m_curl->isRunning()) {
        disconnectServer();
        return;
    }
    const int index = m_servers->currentIndex();
    if (index < 0 || index >= m_settings.size())
        return;
    m_site = RemoteSite(m_settings.at(index));
    if (const QString problem = m_site.problem(); !problem.isEmpty()) {
        m_remote->setPlaceholder(problem);
        return;
    }
    m_remote->setPlaceholder(tr("Connexion à %1…").arg(m_site.settings().name));
    const auto open = [this](const QString &dir) {
        run(m_site.list(dir), [this, dir](const QByteArray &output) {
            m_connected = true;
            m_remoteModel->setEntries(RemoteListing::parse(output));
            m_remote->setPath(dir);
            m_remote->setPlaceholder({});
            updateButtons();
        });
    };
    const QString wanted = m_site.settings().path;
    if (wanted.startsWith(QLatin1Char('/'))) {
        open(QDir::cleanPath(wanted));
        return;
    }
    // Dossier d'accueil demandé au serveur ; un chemin relatif en part.
    run(m_site.home(), [open, wanted](const QByteArray &output) {
        QString home = QString::fromUtf8(output).trimmed();
        if (!home.startsWith(QLatin1Char('/')))
            home = QStringLiteral("/");
        QString path = wanted.startsWith(QLatin1Char('~')) ? wanted.mid(1) : wanted;
        while (path.startsWith(QLatin1Char('/')))
            path.remove(0, 1);
        open(QDir::cleanPath(RemoteListing::join(home, path)));
    });
}

void TransferSpace::disconnectServer()
{
    m_curl->abort();
    m_done = {};
    m_connected = false;
    m_status->clear();
    m_remoteModel->setEntries({});
    m_remote->setPath({});
    m_remote->setPlaceholder(m_settings.isEmpty()
                                 ? tr("Aucun serveur pour l'instant.\n« Mes serveurs… » ouvre config.json au bon endroit.")
                                 : tr("Choisis un serveur, puis « Se connecter »."));
    updateButtons();
}

void TransferSpace::openRemoteDir(const QString &dir)
{
    if (!m_connected || !dir.startsWith(QLatin1Char('/')))
        return;
    const QString path = QDir::cleanPath(dir);
    run(m_site.list(path), [this, path](const QByteArray &output) {
        m_remoteModel->setEntries(RemoteListing::parse(output));
        m_remote->setPath(path);
    });
}

void TransferSpace::refreshRemote()
{
    if (m_connected && !m_curl->isRunning())
        openRemoteDir(m_remote->path());
}

// --- Fichiers d'ici --------------------------------------------------------------

void TransferSpace::setLocalDir(const QString &dir)
{
    const QString path = QDir::cleanPath(dir.startsWith(QLatin1Char('~')) ? QDir::homePath() + dir.mid(1) : dir);
    if (!QFileInfo(path).isDir()) {
        Q_EMIT message(tr("Dossier introuvable : %1").arg(path));
        return;
    }
    m_local->view()->clearSelection();
    m_local->view()->setRootIndex(m_localModel->index(path));
    m_local->setPath(path);
}

QString TransferSpace::localFile(const QModelIndex &index) const
{
    return m_localModel->filePath(index);
}

// --- Transferts -------------------------------------------------------------------

bool TransferSpace::confirmReplace(const QStringList &names)
{
    if (names.isEmpty())
        return true;
    return m_confirm(names.size() == 1 ? tr("« %1 » existe déjà à l'arrivée. Le remplacer ?").arg(names.first())
                                       : tr("%1 éléments existent déjà à l'arrivée. Les remplacer ?\n\n%2")
                                             .arg(names.size())
                                             .arg(names.first(qMin<qsizetype>(names.size(), 10)).join(QLatin1Char('\n'))));
}

void TransferSpace::uploadSelection()
{
    if (!m_connected)
        return;
    QStringList files;
    QStringList existing;
    for (const QModelIndex &index : m_local->selectedRows()) {
        files << localFile(index);
        if (const QString name = QFileInfo(files.last()).fileName(); m_remoteModel->containsName(name))
            existing << name;
    }
    if (files.isEmpty()) {
        Q_EMIT message(tr("Choisis d'abord des fichiers à gauche"));
        return;
    }
    if (!confirmReplace(existing))
        return;
    for (const QString &file : std::as_const(files))
        m_queue->upload(m_site, file, RemoteListing::join(m_remote->path(), QFileInfo(file).fileName()));
}

void TransferSpace::downloadSelection()
{
    if (!m_connected)
        return;
    QList<RemoteEntry> entries;
    QStringList existing;
    const QDir dir(m_local->path());
    for (const QModelIndex &index : m_remote->selectedRows()) {
        const RemoteEntry &entry = m_remoteModel->entry(index.row());
        if (!entry.usable)
            continue;
        entries << entry;
        if (dir.exists(entry.name))
            existing << entry.name;
    }
    if (entries.isEmpty()) {
        Q_EMIT message(tr("Choisis d'abord des fichiers à droite"));
        return;
    }
    if (!confirmReplace(existing))
        return;
    // Un lien est reçu comme le fichier qu'il désigne ; vers un dossier, l'échec le dit.
    for (const RemoteEntry &entry : std::as_const(entries))
        m_queue->download(m_site, RemoteListing::join(m_remote->path(), entry.name), dir.filePath(entry.name),
                          entry.type == RemoteEntry::Type::Folder,
                          entry.type == RemoteEntry::Type::Link ? RemoteSite::UnknownSize : entry.size);
}

void TransferSpace::editRemote(int row)
{
    const RemoteEntry entry = m_remoteModel->entry(row);
    if (!m_connected || !entry.usable)
        return;
    const QString remote = RemoteListing::join(m_remote->path(), entry.name);
    for (auto it = m_edited.cbegin(); it != m_edited.cend(); ++it) {
        // Encore ouvert, ou pas arrivé au serveur : garder les modifications. Sinon, le fichier
        // a pu changer là-bas : il est reçu de nouveau.
        if (it->remote == remote && it->site.settings() == m_site.settings() && it->opened
            && (it->unsent || (m_isOpen && m_isOpen(it.key())))) {
            Q_EMIT openFileRequested(it.key());
            return;
        }
    }
    constexpr qint64 Large = 20 * 1000 * 1000;
    if (entry.size > Large
        && !m_confirm(tr("« %1 » fait %2. L'ouvrir dans l'éditeur ?").arg(entry.name, RemoteListing::sizeText(entry.size))))
        return;
    if (!m_editDir)
        m_editDir = std::make_unique<QTemporaryDir>();
    // Un sous-dossier par fichier : deux « index.html » ne se mélangent pas.
    const QString dir = m_editDir->filePath(QString::number(++m_editCount));
    if (!m_editDir->isValid() || !QDir().mkpath(dir)) {
        Q_EMIT errorOccurred(tr("Transferts"), tr("Dossier temporaire impossible à créer"));
        return;
    }
    // Chemin sans lien symbolique : celui que rendra l'onglet en enregistrant.
    const QString local = QFileInfo(dir).canonicalFilePath() + QLatin1Char('/') + entry.name;
    m_edited.insert(local, {m_site, remote});
    // Un lien annonce sa propre taille, pas celle du fichier.
    m_queue->download(m_site, remote, local, false, entry.type == RemoteEntry::Type::Link ? Large : entry.size);
}

void TransferSpace::onFileSaved(const QString &path)
{
    const auto it = m_edited.find(path);
    if (it == m_edited.end())
        return;
    it->unsent = true;
    m_queue->upload(it->site, path, it->remote);
}

// --- Renommer, supprimer, créer ----------------------------------------------------

void TransferSpace::showMenu(bool remote, const QPoint &pos)
{
    if (remote && !m_connected)
        return;
    const QModelIndexList rows = (remote ? m_remote : m_local)->selectedRows();
    QMenu menu(this);
    if (!rows.isEmpty()) {
        if (remote) {
            menu.addAction(tr("Recevoir"), this, &TransferSpace::downloadSelection);
            const int row = rows.first().row();
            if (rows.size() == 1 && m_remoteModel->entry(row).type == RemoteEntry::Type::File)
                menu.addAction(tr("Ouvrir dans l'éditeur"), this, [this, row] { editRemote(row); });
        } else if (m_connected) {
            menu.addAction(tr("Envoyer"), this, &TransferSpace::uploadSelection);
        }
        menu.addSeparator();
        if (rows.size() == 1)
            menu.addAction(tr("Renommer… (F2)"), this, [this, remote] { renameSelected(remote); });
        menu.addAction(remote ? tr("Supprimer… (Suppr)") : tr("Mettre à la corbeille… (Suppr)"), this,
                       [this, remote] { removeSelected(remote); });
    }
    menu.addAction(tr("Nouveau dossier…"), this, [this, remote] { makeFolder(remote); });
    menu.exec(pos);
}

void TransferSpace::renameSelected(bool remote)
{
    const QModelIndexList rows = (remote ? m_remote : m_local)->selectedRows();
    if (rows.size() != 1)
        return;
    const QString old = remote ? m_remoteModel->entry(rows.first().row()).name : QFileInfo(localFile(rows.first())).fileName();
    if (remote && !m_remoteModel->entry(rows.first().row()).usable)
        return;
    const QString name = m_askName(tr("Renommer"), old);
    if (name.isEmpty() || name == old)
        return;
    if (!RemoteListing::isSafeName(name)) {
        Q_EMIT message(tr("Nom non accepté"));
    } else if (remote) {
        if (m_remoteModel->containsName(name))   // certains serveurs écraseraient sans rien dire
            Q_EMIT message(tr("« %1 » existe déjà").arg(name));
        else
            run(m_site.rename(RemoteListing::join(m_remote->path(), old), RemoteListing::join(m_remote->path(), name)),
                [this](const QByteArray &) { refreshRemote(); });
    } else if (!QDir(m_local->path()).rename(old, name)) {
        Q_EMIT message(tr("« %1 » n'a pas pu être renommé").arg(old));
    }
}

void TransferSpace::removeSelected(bool remote)
{
    const QModelIndexList rows = (remote ? m_remote : m_local)->selectedRows();
    if (rows.isEmpty())
        return;
    if (!remote) {
        QStringList files;
        for (const QModelIndex &index : rows)
            files << localFile(index);
        if (!m_confirm(tr("Mettre %1 élément(s) à la corbeille ?").arg(files.size())))
            return;
        for (const QString &file : std::as_const(files)) {
            if (!QFile::moveToTrash(file))
                Q_EMIT message(tr("Corbeille impossible pour %1").arg(file));
        }
        return;
    }
    // Pas de corbeille sur le serveur : un élément à la fois, et les dossiers vides seulement.
    if (rows.size() != 1) {
        Q_EMIT message(tr("Sur le serveur, un seul élément se supprime à la fois"));
        return;
    }
    const RemoteEntry entry = m_remoteModel->entry(rows.first().row());
    if (!entry.usable || !m_confirm(tr("Supprimer « %1 » du serveur ? C'est définitif.").arg(entry.name)))
        return;
    run(m_site.remove(RemoteListing::join(m_remote->path(), entry.name), entry.type == RemoteEntry::Type::Folder),
        [this](const QByteArray &) { refreshRemote(); });
}

void TransferSpace::makeFolder(bool remote)
{
    const QString name = m_askName(tr("Nouveau dossier"), {});
    if (name.isEmpty())
        return;
    if (!RemoteListing::isSafeName(name))
        Q_EMIT message(tr("Nom non accepté"));
    else if (remote)
        run(m_site.makeFolder(RemoteListing::join(m_remote->path(), name)), [this](const QByteArray &) { refreshRemote(); });
    else if (!QDir(m_local->path()).mkdir(name))
        Q_EMIT message(tr("Dossier « %1 » non créé").arg(name));
}
