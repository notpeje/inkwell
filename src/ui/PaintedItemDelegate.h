#pragma once

// Base des délégués qui dessinent eux-mêmes le texte de leurs lignes (recherche floue,
// résultats de recherche, graphe Git) : le fond (sélection, survol, focus) reste celui
// du style, pour ressembler aux autres vues.

#include <QStyledItemDelegate>

class PaintedItemDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    using QStyledItemDelegate::QStyledItemDelegate;

protected:
    // Fond de la ligne par le style (sélection, survol, icône), sans le texte.
    void drawBackground(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const;
};
