#pragma once

// Tri et filtre du tableau de fiches. Filtre : tous les mots tapés, dans n'importe quelle
// colonne, sans casse ni accents. Tri : nombres par valeur (« 9 » avant « 10 », « v2 » avant « v10 »),
// quelle que soit la langue du système ; cases vides toujours à la fin.

#include <QCollator>
#include <QSortFilterProxyModel>
#include <QStringList>

class NoteTableFilter : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit NoteTableFilter(QObject *parent = nullptr);
    void setText(const QString &text);

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;

private:
    int compare(const QString &a, const QString &b) const;

    QStringList m_words;
    QCollator m_collator;
};
