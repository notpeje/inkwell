#include "mail/MailListModel.h"

#include "ui/ToolTip.h"

#include <QFont>

MailListModel::MailListModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void MailListModel::setMessages(const QList<MailHeader> &messages)
{
    beginResetModel();
    m_messages = messages;
    endResetModel();
}

int MailListModel::rowOf(quint32 uid) const
{
    for (qsizetype i = 0; i < m_messages.size(); ++i) {
        if (m_messages[i].uid == uid)
            return static_cast<int>(i);
    }
    return -1;
}

QString MailListModel::shortFrom(const QString &from)
{
    const qsizetype open = from.lastIndexOf(QLatin1Char('<'));
    if (open < 0)
        return from;
    QString name = from.left(open).trimmed();
    if (name.size() >= 2 && name.startsWith(QLatin1Char('"')) && name.endsWith(QLatin1Char('"')))
        name = name.mid(1, name.size() - 2).trimmed();
    if (!name.isEmpty())
        return name;
    QString address = from.mid(open + 1);
    address.remove(QLatin1Char('>'));
    return address.trimmed();
}

QString MailListModel::formatDate(const QDateTime &date)
{
    return date.isValid() ? date.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")) : QString();
}

int MailListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_messages.size());
}

int MailListModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant MailListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_messages.size())
        return {};
    const MailHeader &message = m_messages.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case FromColumn:
            return shortFrom(message.from);
        case SubjectColumn:
            return message.subject.isEmpty() ? tr("(sans objet)") : message.subject;
        case DateColumn:
            return formatDate(message.date);
        }
        return {};
    case Qt::ToolTipRole:
        return ToolTip::plain(message.from + QLatin1Char('\n') + message.subject);
    case Qt::FontRole:
        if (!message.seen) {
            QFont font;
            font.setBold(true);
            return font;
        }
        return {};
    case UidRole:
        return message.uid;
    case SeenRole:
        return message.seen;
    case TimeRole:
        return message.date;
    }
    return {};
}

QVariant MailListModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    switch (section) {
    case FromColumn:
        return tr("De");
    case SubjectColumn:
        return tr("Objet");
    case DateColumn:
        return tr("Date");
    }
    return {};
}
