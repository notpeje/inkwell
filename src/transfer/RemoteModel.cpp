#include "transfer/RemoteModel.h"

#include "ui/ToolTip.h"

#include <QApplication>
#include <QPalette>

#include <algorithm>

void RemoteModel::setEntries(QList<RemoteEntry> entries)
{
    beginResetModel();
    m_entries = std::move(entries);
    sortEntries();
    endResetModel();
}

bool RemoteModel::containsName(const QString &name) const
{
    return std::any_of(m_entries.begin(), m_entries.end(), [&name](const RemoteEntry &e) { return e.name == name; });
}

int RemoteModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
}

int RemoteModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant RemoteModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};
    const RemoteEntry &entry = m_entries.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
        if (index.column() == Name)
            return entry.name;
        if (index.column() == Size)
            return entry.type == RemoteEntry::Type::File ? RemoteListing::sizeText(entry.size) : QString();
        return entry.date;
    case Qt::DecorationRole:
        if (index.column() == Name)
            return m_icons.icon(entry.type == RemoteEntry::Type::File ? QAbstractFileIconProvider::File
                                                                      : QAbstractFileIconProvider::Folder);
        return {};
    case Qt::TextAlignmentRole:
        return index.column() == Size ? QVariant(Qt::AlignRight | Qt::AlignVCenter) : QVariant();
    case Qt::ForegroundRole:
        return entry.usable ? QVariant() : QVariant(QApplication::palette().brush(QPalette::PlaceholderText));
    case Qt::ToolTipRole:
        return ToolTip::plain(entry.usable ? entry.name : tr("Nom illisible ou dangereux : non utilisable ici"));
    default:
        return {};
    }
}

QVariant RemoteModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
        return {};
    return section == Name ? tr("Nom") : section == Size ? tr("Taille") : tr("Date");
}

void RemoteModel::sort(int column, Qt::SortOrder order)
{
    m_sortColumn = column;
    m_order = order;
    beginResetModel();
    sortEntries();
    endResetModel();
}

void RemoteModel::sortEntries()
{
    std::stable_sort(m_entries.begin(), m_entries.end(), [this](const RemoteEntry &a, const RemoteEntry &b) {
        const bool fileA = a.type == RemoteEntry::Type::File;
        const bool fileB = b.type == RemoteEntry::Type::File;
        if (fileA != fileB)
            return fileB;   // dossiers en tête, quel que soit le sens
        int order = 0;
        if (m_sortColumn == Size)
            order = a.size < b.size ? -1 : a.size > b.size ? 1 : 0;
        if (order == 0)   // date : texte du serveur, sans ordre sûr ; tri par nom
            order = QString::localeAwareCompare(a.name, b.name);
        return m_order == Qt::AscendingOrder ? order < 0 : order > 0;
    });
}
