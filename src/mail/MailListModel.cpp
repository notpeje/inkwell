#include "mail/MailListModel.h"

#include "ui/ShortDate.h"

#include <algorithm>

void MailListModel::setMessages(const QList<MailSummary> &messages, bool showRecipient)
{
    beginResetModel();
    m_messages = messages;
    m_showRecipient = showRecipient;
    rebuild();
    endResetModel();
}

void MailListModel::setFilter(const QString &text)
{
    beginResetModel();
    m_filter = text.trimmed();
    rebuild();
    endResetModel();
}

void MailListModel::rebuild()
{
    m_rows.clear();
    for (int i = 0; i < m_messages.size(); ++i) {
        const MailSummary &m = m_messages.at(i);
        const MailAddress &who = m_showRecipient ? m.to : m.from;
        if (m_filter.isEmpty() || m.subject.contains(m_filter, Qt::CaseInsensitive)
            || who.display().contains(m_filter, Qt::CaseInsensitive))
            m_rows << i;
    }
}

MailSummary *MailListModel::find(quint32 uid)
{
    const auto it = std::find_if(m_messages.begin(), m_messages.end(), [uid](const MailSummary &m) { return m.uid == uid; });
    return it == m_messages.end() ? nullptr : &*it;
}

int MailListModel::rowOf(quint32 uid) const
{
    for (int row = 0; row < m_rows.size(); ++row) {
        if (message(row).uid == uid)
            return row;
    }
    return -1;
}

void MailListModel::setSeen(quint32 uid, bool seen)
{
    if (MailSummary *m = find(uid))
        m->seen = seen;
    if (const int row = rowOf(uid); row >= 0)
        Q_EMIT dataChanged(index(row), index(row));
}

void MailListModel::setAnswered(quint32 uid)
{
    if (MailSummary *m = find(uid))
        m->answered = true;
    if (const int row = rowOf(uid); row >= 0)
        Q_EMIT dataChanged(index(row), index(row));
}

void MailListModel::remove(quint32 uid)
{
    const int row = rowOf(uid);
    if (row >= 0)
        beginRemoveRows({}, row, row);
    m_messages.removeIf([uid](const MailSummary &m) { return m.uid == uid; });
    rebuild();
    if (row >= 0)
        endRemoveRows();
}

int MailListModel::unreadCount() const
{
    return static_cast<int>(std::count_if(m_messages.begin(), m_messages.end(), [](const MailSummary &m) { return !m.seen; }));
}

int MailListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

QVariant MailListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};
    const MailSummary &m = message(index.row());
    const MailAddress &who = m_showRecipient ? m.to : m.from;
    const QString subject = m.subject.isEmpty() ? tr("(sans objet)") : m.subject;
    switch (role) {
    case WhoRole: {
        const QString name = who.name.isEmpty() ? who.email : who.name;
        return m_showRecipient ? tr("à %1").arg(name) : name;
    }
    case SubjectRole:
        return subject;
    case DateRole:
        return ShortDate::format(m.date);
    case SeenRole:
        return m.seen;
    case AnsweredRole:
        return m.answered;
    case Qt::AccessibleTextRole:
        return QString(who.display() + QStringLiteral(", ") + subject);
    default:
        return {};
    }
}
