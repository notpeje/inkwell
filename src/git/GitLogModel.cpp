#include "git/GitLogModel.h"

#include <QDateTime>
#include <QLocale>

GitLogModel::GitLogModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void GitLogModel::setCommits(const QList<GitLog::Commit> &commits)
{
    m_log = commits;
    rebuild();
}

void GitLogModel::setWorkingChanges(bool present, const QString &headOid)
{
    if (present == m_working && (!present || headOid == m_headOid))
        return;
    m_working = present;
    m_headOid = headOid;
    rebuild();
}

void GitLogModel::rebuild()
{
    beginResetModel();
    m_commits = m_log;
    if (m_working) {
        GitLog::Commit working;
        working.subject = tr("Modifications en cours");
        if (!m_headOid.isEmpty())
            working.parents = {m_headOid};
        m_commits.prepend(working);
    }
    m_rows = GitGraphLayout::compute(m_commits);
    m_graphWidth = GitGraphLayout::maxWidth(m_rows);
    endResetModel();
}

int GitLogModel::rowOf(const QString &oid) const
{
    for (int i = 0; i < m_commits.size(); ++i) {
        if (m_commits.at(i).oid == oid)
            return i;
    }
    return -1;
}

QString GitLogModel::formatTime(qint64 secs)
{
    return QDateTime::fromSecsSinceEpoch(secs).toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

QString GitLogModel::shortTime(qint64 secs, const QDate &today)
{
    const QDateTime time = QDateTime::fromSecsSinceEpoch(secs);
    if (time.date() == today)
        return time.toString(QStringLiteral("HH:mm"));
    return QLocale().toString(time.date(), time.date().year() == today.year() ? QStringLiteral("d MMM")
                                                                              : QStringLiteral("d MMM yyyy"));
}

int GitLogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_commits.size());
}

int GitLogModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant GitLogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_commits.size())
        return {};
    const GitLog::Commit &c = m_commits.at(index.row());
    if (role == OidRole)
        return c.oid;
    if (isWorkingRow(index.row())) {
        if (role == Qt::ToolTipRole)
            return tr("Modifications pas encore committées (git diff HEAD)");
        if (role == Qt::DisplayRole && index.column() == DescriptionColumn)
            return c.subject;
        return {};
    }
    if (role == Qt::ToolTipRole) {
        QString tip = c.oid + QLatin1Char('\n') + c.author + QStringLiteral(", ") + formatTime(c.time);
        if (!c.refs.isEmpty())
            tip += QLatin1Char('\n') + c.refs.join(QStringLiteral(", "));
        return QString(tip + QStringLiteral("\n\n") + c.subject);
    }
    if (role != Qt::DisplayRole)
        return {};
    switch (index.column()) {
    case DescriptionColumn:
        return c.subject;
    case AuthorColumn:
        return c.author;
    case DateColumn:
        return shortTime(c.time, QDate::currentDate());
    case OidColumn:
        return c.oid.left(7);
    default:
        return {};
    }
}

QVariant GitLogModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    switch (section) {
    case DescriptionColumn:
        return tr("Description");
    case AuthorColumn:
        return tr("Auteur");
    case DateColumn:
        return tr("Date");
    case OidColumn:
        return tr("Commit");
    default:
        return {};
    }
}
