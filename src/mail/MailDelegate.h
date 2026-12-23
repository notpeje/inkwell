#pragma once

// Ligne d'un message : expéditeur et date, sujet dessous ; gras et point tant qu'il n'est
// pas lu.

#include "ui/PaintedItemDelegate.h"

class MailDelegate : public PaintedItemDelegate
{
    Q_OBJECT

public:
    using PaintedItemDelegate::PaintedItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};
