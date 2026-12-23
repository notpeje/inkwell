#include "transfer/TransferQueue.h"

#include "net/CurlCommand.h"
#include "transfer/RemoteListing.h"
#include "ui/ToolTip.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cstdio>

namespace {

constexpr int MaxDepth = 64;

QString partFile(const QString &local)
{
    return local + QStringLiteral(".ik-part");
}

} // namespace

TransferQueue::TransferQueue(QObject *parent)
    : QAbstractTableModel(parent)
    , m_curl(new CurlCommand(this))
{
    connect(m_curl, &CurlCommand::finished, this, &TransferQueue::onFinished);
    connect(m_curl, &CurlCommand::progress, this, [this](int percent) {
        if (m_current < 0)
            return;
        m_jobs[m_current].percent = percent;
        const QModelIndex cell = index(m_current, Status);
        Q_EMIT dataChanged(cell, cell);
    });
}

void TransferQueue::upload(const RemoteSite &site, const QString &local, const QString &remote)
{
    const QFileInfo info(local);
    if (!info.isDir()) {
        add({{Kind::Upload, site, local, remote}});
    } else {
        QDirIterator it(local, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
        const QDir root(local);
        QList<Job> files;
        while (it.hasNext()) {
            const QString file = it.next();
            files << Job{Kind::Upload, site, file, RemoteListing::join(remote, root.relativeFilePath(file))};
        }
        add(std::move(files));
    }
    startNext();
}

void TransferQueue::download(const RemoteSite &site, const QString &remote, const QString &local, bool isFolder, qint64 size)
{
    Job job{isFolder ? Kind::DownloadFolder : Kind::Download, site, local, remote};
    job.size = size;
    add({job});
    startNext();
}

void TransferQueue::add(QList<Job> jobs)
{
    const qsizetype skipped = jobs.size() - qMin(jobs.size(), MaxJobs - m_jobs.size());
    if (skipped > 0) {
        jobs.resize(jobs.size() - skipped);
        Q_EMIT full(skipped);
    }
    if (jobs.isEmpty())
        return;
    for (Job &job : jobs) {
        // Un nom local peut contenir un retour à la ligne, qui couperait une commande FTP.
        const QStringList parts = job.remote.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (!std::all_of(parts.cbegin(), parts.cend(), &RemoteListing::isSafeName)) {
            job.state = State::Failed;
            job.error = tr("nom de fichier non accepté");
        }
        ++m_counts[size_t(job.state)];
    }
    const int row = static_cast<int>(m_jobs.size());
    beginInsertRows({}, row, row + static_cast<int>(jobs.size()) - 1);
    m_jobs << jobs;
    endInsertRows();
    Q_EMIT changed();
}

void TransferQueue::startNext()
{
    if (m_current >= 0)
        return;
    const auto next = std::find_if(m_jobs.cbegin() + m_firstWaiting, m_jobs.cend(),
                                   [](const Job &j) { return j.state == State::Waiting; });
    m_firstWaiting = next - m_jobs.cbegin();
    if (next == m_jobs.cend()) {
        Q_EMIT idle();
        return;
    }
    m_current = static_cast<int>(m_firstWaiting);
    setState(m_current, State::Running);
    const Job &job = m_jobs.at(m_current);
    switch (job.kind) {
    case Kind::Upload:
        m_curl->start(job.site.upload(job.local, job.remote));
        break;
    case Kind::Download:
        if (!QDir().mkpath(QFileInfo(job.local).absolutePath())) {
            onFinished(23, {}, CurlCommand::describe(23, {}));
            return;
        }
        QFile::remove(partFile(job.local));
        m_curl->start(job.site.download(job.remote, partFile(job.local), job.size));
        break;
    case Kind::DownloadFolder:
        m_curl->start(job.site.list(job.remote));
        break;
    }
}

void TransferQueue::onFinished(int code, const QByteArray &output, const QString &error)
{
    if (m_current < 0)
        return;
    const int row = std::exchange(m_current, -1);
    const Job job = m_jobs.at(row);   // copie : la liste peut grandir
    QString problem = code == 0 ? QString() : error;
    if (code == 0 && job.kind == Kind::DownloadFolder)
        problem = expandFolder(job, output);
    else if (code == 0 && job.kind == Kind::Download)
        problem = completeDownload(job);
    else if (job.kind == Kind::Download)
        QFile::remove(partFile(job.local));
    setState(row, problem.isEmpty() ? State::Done : State::Failed, problem);
    if (problem.isEmpty() && job.kind == Kind::Upload)
        Q_EMIT uploaded(job.local, job.remote);
    else if (job.kind == Kind::Upload)
        Q_EMIT uploadFailed(job.local, problem);
    else if (problem.isEmpty())
        Q_EMIT downloaded(job.local);
    // Pas d'appel direct : une longue suite d'échecs immédiats remplirait la pile.
    QMetaObject::invokeMethod(this, &TransferQueue::startNext, Qt::QueuedConnection);
}

QString TransferQueue::expandFolder(const Job &job, const QByteArray &listing)
{
    if (job.depth >= MaxDepth)
        return tr("trop de dossiers imbriqués");
    if (!QDir().mkpath(job.local))
        return CurlCommand::describe(23, {});
    int skipped = 0;
    QList<Job> children;
    for (const RemoteEntry &entry : RemoteListing::parse(listing)) {
        if (!entry.usable || entry.type == RemoteEntry::Type::Link) {
            ++skipped;
            continue;
        }
        Job child{entry.type == RemoteEntry::Type::Folder ? Kind::DownloadFolder : Kind::Download, job.site,
                  RemoteListing::join(job.local, entry.name), RemoteListing::join(job.remote, entry.name)};
        child.depth = job.depth + 1;
        child.size = entry.size;
        children << child;
    }
    add(std::move(children));
    return skipped == 0 ? QString() : tr("%1 élément(s) laissé(s) de côté (liens ou noms illisibles)").arg(skipped);
}

QString TransferQueue::completeDownload(const Job &job)
{
    const QString part = partFile(job.local);
    if (!QFileInfo::exists(part)) {   // fichier vide : curl peut ne rien créer
        QFile empty(part);
        if (!empty.open(QIODevice::WriteOnly))
            return CurlCommand::describe(23, {});
    }
    // rename(2) remplace d'un coup ; QFile::rename refuse un fichier existant.
    if (std::rename(QFile::encodeName(part).constData(), QFile::encodeName(job.local).constData()) != 0) {
        QFile::remove(part);
        return CurlCommand::describe(23, {});
    }
    return {};
}

void TransferQueue::setState(int row, State state, const QString &error)
{
    changeState(row, state, error);
    Q_EMIT dataChanged(index(row, 0), index(row, ColumnCount - 1));
    Q_EMIT changed();
}

void TransferQueue::changeState(int row, State state, const QString &error)
{
    Job &job = m_jobs[row];
    --m_counts[size_t(job.state)];
    ++m_counts[size_t(state)];
    job.state = state;
    job.error = error;
    if (state == State::Running)
        job.percent = 0;
    if (state == State::Waiting)
        m_firstWaiting = qMin<qsizetype>(m_firstWaiting, row);
}

void TransferQueue::changeStates(const QList<State> &from, State to)
{
    int first = -1;
    int last = -1;
    for (int row = 0; row < m_jobs.size(); ++row) {
        if (!from.contains(m_jobs.at(row).state))
            continue;
        changeState(row, to);
        first = first < 0 ? row : first;
        last = row;
    }
    if (first < 0)
        return;
    Q_EMIT dataChanged(index(first, 0), index(last, ColumnCount - 1));
    Q_EMIT changed();
}

void TransferQueue::cancelAll()
{
    if (m_current >= 0) {
        m_curl->abort();
        const Job &job = m_jobs.at(m_current);
        if (job.kind == Kind::Download)
            QFile::remove(partFile(job.local));
        m_current = -1;
    }
    changeStates({State::Waiting, State::Running}, State::Cancelled);
}

void TransferQueue::retryFailed()
{
    changeStates({State::Failed, State::Cancelled}, State::Waiting);
    startNext();
}

void TransferQueue::clearFinished()
{
    beginResetModel();
    const auto finished = [](const Job &j) { return j.state != State::Waiting && j.state != State::Running; };
    m_jobs.removeIf(finished);
    m_firstWaiting = 0;
    for (const State state : {State::Done, State::Failed, State::Cancelled})
        m_counts[size_t(state)] = 0;
    // Le transfert en cours a pu changer de ligne ; des échecs remis en attente peuvent le précéder.
    const auto running = std::find_if(m_jobs.cbegin(), m_jobs.cend(), [](const Job &j) { return j.state == State::Running; });
    m_current = running == m_jobs.cend() ? -1 : static_cast<int>(running - m_jobs.cbegin());
    endResetModel();
    Q_EMIT changed();
}

bool TransferQueue::isUploadWaiting(const QString &local) const
{
    return std::any_of(m_jobs.cbegin(), m_jobs.cend(), [&local](const Job &j) {
        return j.kind == Kind::Upload && j.state == State::Waiting && j.local == local;
    });
}

bool TransferQueue::isActive() const
{
    return m_current >= 0 || count(State::Waiting) > 0;
}

int TransferQueue::count(State state) const
{
    return m_counts[size_t(state)];
}

int TransferQueue::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_jobs.size());
}

int TransferQueue::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant TransferQueue::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};
    const Job &job = m_jobs.at(index.row());
    if (role == Qt::ToolTipRole)
        return ToolTip::plain(job.local + QLatin1Char('\n') + job.site.settings().name + QStringLiteral(" : ") + job.remote
                              + (job.error.isEmpty() ? QString() : QLatin1Char('\n') + job.error));
    if (role != Qt::DisplayRole)
        return {};
    switch (index.column()) {
    case Name:
        return QFileInfo(job.kind == Kind::Upload ? job.local : job.remote).fileName();
    case Direction:
        return job.kind == Kind::Upload ? tr("envoi → %1").arg(job.site.settings().name)
                                        : tr("réception ← %1").arg(job.site.settings().name);
    default:
        break;
    }
    switch (job.state) {
    case State::Waiting:
        return tr("en attente");
    case State::Running:
        return QStringLiteral("%1 %").arg(job.percent);
    case State::Done:
        return tr("terminé");
    case State::Cancelled:
        return tr("annulé");
    case State::Failed:
        return tr("échec : %1").arg(job.error);
    }
    return {};
}

QVariant TransferQueue::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    return section == Name ? tr("Fichier") : section == Direction ? tr("Sens") : tr("État");
}
