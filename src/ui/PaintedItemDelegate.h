#pragma once

// Base des délégués qui dessinent eux-mêmes le texte de leurs lignes (recherche floue,
// résultats de recherche, graphe Git) : fond du style, ou fond arrondi des vues d'une colonne.

#include <QStyledItemDelegate>

class PaintedItemDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    using QStyledItemDelegate::QStyledItemDelegate;

protected:
    // Fond de la ligne par le style (sélection, survol, icône), sans le texte.
    void drawBackground(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const;
    // Fond arrondi, en retrait des bords de la vue : choix, ou survol plus léger.
    static void drawRoundedBackground(QPainter *painter, const QStyleOptionViewItem &option);
};
