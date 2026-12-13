#include "project/GitStatusProxy.h"

#include <QFileInfo>
#include <QFileSystemModel>

#include <algorithm>
#include <utility>

namespace {

QString parentOf(const QString &path)
{
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    return slash > 0 ? path.left(slash) : QString();
}

} // namespace

GitStatusProxy::Kind GitStatusProxy::kindFor(const GitRepository::FileStatus &status)
{
    const char x = status.index;
    const char y = status.worktree;
    if (x == '!')
        return Kind::Ignored;
    if (x == '?')
        return Kind::Added;
    if (x == 'U' || y == 'U' || (x == 'A' && y == 'A') || (x == 'D' && y == 'D'))
        return Kind::Conflict;
    if (x == 'A' || x == 'R' || x == 'C')
        return Kind::Added;
    return Kind::Modified;
}

GitStatusProxy::GitStatusProxy(QObject *parent)
    : QIdentityProxyModel(parent)
{
    setTheme(Theme::dark());
}

void GitStatusProxy::setRepository(GitRepository *repository)
{
    if (m_repository == repository)
        return;
    if (m_repository)
        m_repository->disconnect(this);
    m_repository = repository;
    if (m_repository)
        connect(m_repository, &GitRepository::changed, this, &GitStatusProxy::rebuild);
    rebuild();
}

void GitStatusProxy::setRootPath(const QString &path)
{
    if (path == m_rootPath)
        return;
    m_rootPath = path;
    rebuild();
}

void GitStatusProxy::setTheme(const Theme &theme)
{
    m_added = theme.gitAdded;
    m_modified = theme.gitModified;
    m_conflict = theme.gitConflict;
    m_ignored = theme.gitIgnored;
    // Lignes colorées : nouvelle couleur (un état vide les fait toutes différer).
    notifyChanges({}, {});
}

QColor GitStatusProxy::colorFor(Kind kind) const
{
    switch (kind) {
    case Kind::Ignored: return m_ignored;
    case Kind::Added: return m_added;
    case Kind::Modified: return m_modified;
    case Kind::Conflict: return m_conflict;
    case Kind::None: break;
    }
    return {};
}

GitStatusProxy::Kind GitStatusProxy::kindOf(const QString &path) const
{
    return kindIn(m_state, path);
}

GitStatusProxy::Kind GitStatusProxy::kindIn(const State &state, const QString &path)
{
    Kind kind = state.paths.value(path, Kind::None);
    if (state.subtrees.isEmpty())
        return kind;
    // Le plus proche dossier non suivi ou ignoré qui contient le chemin.
    for (QString dir = parentOf(path); !dir.isEmpty(); dir = parentOf(dir)) {
        const auto it = state.subtrees.constFind(dir);
        if (it != state.subtrees.cend())
            return std::max(kind, *it);
    }
    return kind;
}

QVariant GitStatusProxy::data(const QModelIndex &index, int role) const
{
    if (role == Qt::ForegroundRole && index.column() == 0 && !m_state.paths.isEmpty()) {
        const QString path = QIdentityProxyModel::data(index, QFileSystemModel::FilePathRole).toString();
        const QColor color = colorFor(kindOf(path));
        if (color.isValid())
            return color;
    }
    return QIdentityProxyModel::data(index, role);
}

QString GitStatusProxy::repositoryBase() const
{
    const QString top = m_repository ? m_repository->topLevel() : QString();
    if (top.isEmpty() || m_rootPath.isEmpty())
        return top;
    if (m_rootPath == top || m_rootPath.startsWith(top + QLatin1Char('/')))
        return top;
    // Projet ouvert par un lien : la même fin de chemin, au-dessus, est la racine du dépôt.
    const QString canonical = QFileInfo(m_rootPath).canonicalFilePath();
    if (canonical == top)
        return m_rootPath;
    if (canonical.startsWith(top + QLatin1Char('/'))) {
        const QString rest = canonical.mid(top.size());
        if (m_rootPath.endsWith(rest))
            return m_rootPath.chopped(rest.size());
    }
    return top;
}

GitStatusProxy::State GitStatusProxy::buildState() const
{
    State state;
    if (!m_repository || !m_repository->isRepository())
        return state;
    const QString base = repositoryBase();
    const QString prefix = base + QLatin1Char('/');
    const auto &files = m_repository->status().files;
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
        const Kind kind = kindFor(it.value());
        QString path = prefix + it.key();
        const bool isDir = path.endsWith(QLatin1Char('/'));
        if (isDir)
            path.chop(1);
        Kind &own = state.paths[path];
        own = std::max(own, kind);
        if (isDir && (kind == Kind::Added || kind == Kind::Ignored))
            state.subtrees.insert(path, kind);
        if (kind == Kind::Ignored)
            continue;   // un fichier ignoré ne colore pas ses dossiers
        for (QString dir = parentOf(path); dir.startsWith(prefix); dir = parentOf(dir)) {
            Kind &up = state.paths[dir];
            if (up >= kind)
                break;   // les dossiers au-dessus ont déjà au moins cette couleur
            up = kind;
        }
    }
    return state;
}

void GitStatusProxy::rebuild()
{
    State state = buildState();
    if (state.paths == m_state.paths && state.subtrees == m_state.subtrees)
        return;
    const State old = std::exchange(m_state, std::move(state));
    notifyChanges(old, {});
}

void GitStatusProxy::notifyChanges(const State &old, const QModelIndex &parent)
{
    if (!sourceModel())
        return;
    // rowCount ne compte que les entrées déjà chargées : rien n'est lu sur le disque.
    const int rows = rowCount(parent);
    for (int row = 0; row < rows; ++row) {
        const QModelIndex child = index(row, 0, parent);
        const QString path = QIdentityProxyModel::data(child, QFileSystemModel::FilePathRole).toString();
        if (kindIn(old, path) != kindIn(m_state, path) || (old.paths.isEmpty() && kindOf(path) != Kind::None))
            Q_EMIT dataChanged(child, child, {Qt::ForegroundRole});
        if (rowCount(child) > 0)
            notifyChanges(old, child);
    }
}
