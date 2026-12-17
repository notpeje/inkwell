#include "notebook/NoteTableModel.h"

#include <algorithm>

void NoteTableModel::setTable(const QStringList &keys, const QList<Row> &rows)
{
    const bool same = keys == m_keys && std::equal(rows.cbegin(), rows.cend(), m_rows.cbegin(), m_rows.cend(),
                                                   [](const Row &a, const Row &b) { return a.file == b.file; });
    if (!same) {
        beginResetModel();
        m_keys = keys;
        m_rows = rows;
        endResetModel();
        return;
    }
    for (int i = 0; i < rows.size(); ++i) {
        if (rows.at(i) == m_rows.at(i))
            continue;
        m_rows[i] = rows.at(i);
        Q_EMIT dataChanged(index(i, 0), index(i, columnCount() - 1));
    }
}

int NoteTableModel::rowOf(const QString &file) const
{
    const auto it = std::find_if(m_rows.cbegin(), m_rows.cend(), [&file](const Row &r) { return r.file == file; });
    return it == m_rows.cend() ? -1 : int(it - m_rows.cbegin());
}

int NoteTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

int NoteTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_keys.size()) + 1;
}

QVariant NoteTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || (role != Qt::DisplayRole && role != Qt::EditRole))
        return {};
    const Row &row = m_rows.at(index.row());
    return index.column() == NameColumn ? row.name : row.values.value(key(index.column()));
}

QVariant NoteTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal)
        return {};
    if (role == Qt::TextAlignmentRole)
        return int(Qt::AlignLeft | Qt::AlignVCenter);
    if (role != Qt::DisplayRole)
        return {};
    QString title = section == NameColumn ? tr("Nom") : key(section);
    if (!title.isEmpty())
        title[0] = title.at(0).toUpper();
    return title;
}

Qt::ItemFlags NoteTableModel::flags(const QModelIndex &index) const
{
    const Qt::ItemFlags flags = QAbstractTableModel::flags(index);
    return index.isValid() && index.column() != NameColumn ? flags | Qt::ItemIsEditable : flags;
}

bool NoteTableModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || role != Qt::EditRole || index.column() == NameColumn)
        return false;
    const QString text = value.toString().simplified();
    if (text == data(index).toString())
        return true;   // rien tapé : note intacte
    const QString file = m_rows.at(index.row()).file, name = key(index.column());
    if (!m_editor || !m_editor(file, name, text))
        return false;
    // L'écriture a pu changer la table : retrouver la ligne.
    const int row = rowOf(file);
    const qsizetype column = m_keys.indexOf(name) + 1;
    if (row >= 0 && column > 0) {
        m_rows[row].values.insert(name, text);
        const QModelIndex cell = this->index(row, int(column));
        Q_EMIT dataChanged(cell, cell);
    }
    return true;
}
