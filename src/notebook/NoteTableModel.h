#pragma once

// Fiches d'un même type (« type: contact ») : une ligne par note, une colonne par propriété.
// La première colonne est le nom de la note. Écrire dans une case passe par l'éditeur fourni.

#include <QAbstractTableModel>
#include <QHash>
#include <QStringList>

#include <functional>

class NoteTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    struct Row
    {
        QString file;                     // relatif au cahier
        QString name;
        QHash<QString, QString> values;   // par colonne
        bool operator==(const Row &) const = default;
    };
    // Change une propriété d'une note ; faux : refusé.
    using Editor = std::function<bool(const QString &file, const QString &key, const QString &value)>;

    static constexpr int NameColumn = 0;

    using QAbstractTableModel::QAbstractTableModel;

    void setEditor(Editor editor) { m_editor = std::move(editor); }
    // keys : propriétés, dans l'ordre. Mêmes fiches et mêmes colonnes : mise à jour sur place.
    void setTable(const QStringList &keys, const QList<Row> &rows);

    QString file(int row) const { return m_rows.value(row).file; }
    QString key(int column) const { return m_keys.value(column - 1); }   // vide : le nom
    int rowOf(const QString &file) const;

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;

private:
    QStringList m_keys;
    QList<Row> m_rows;
    Editor m_editor;
};
