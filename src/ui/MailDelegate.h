#pragma once

// Ligne de la liste des mails, sur deux lignes : expéditeur et date courte, puis l'objet
// estompé. Un message non lu a un point de couleur et l'expéditeur en gras.

#include "ui/PaintedItemDelegate.h"

class MailDelegate : public PaintedItemDelegate
{
    Q_OBJECT

public:
    using PaintedItemDelegate::PaintedItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};
