#pragma once

// Contenu du dossier distant affiché : nom, taille, date ; dossiers en tête, tri par nom ou
// par taille.

#include "project/FileIconProvider.h"
#include "transfer/RemoteListing.h"

#include <QAbstractTableModel>

class RemoteModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column { Name, Size, Date, ColumnCount };

    using QAbstractTableModel::QAbstractTableModel;

    void setEntries(QList<RemoteEntry> entries);
    const RemoteEntry &entry(int row) const { return m_entries.at(row); }
    bool containsName(const QString &name) const;

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    void sort(int column, Qt::SortOrder order) override;

private:
    void sortEntries();

    FileIconProvider m_icons;
    QList<RemoteEntry> m_entries;
    int m_sortColumn = Name;
    Qt::SortOrder m_order = Qt::AscendingOrder;
};
