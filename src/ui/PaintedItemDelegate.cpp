#include "ui/PaintedItemDelegate.h"

#include "ui/AppStyle.h"

#include <QApplication>
#include <QPainter>

void PaintedItemDelegate::drawBackground(QPainter *painter, const QStyleOptionViewItem &option,
                                         const QModelIndex &index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    opt.text.clear();   // le texte est dessiné par la classe dérivée
    const QWidget *widget = option.widget;
    QStyle *style = widget ? widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);
}

void PaintedItemDelegate::drawRoundedBackground(QPainter *painter, const QStyleOptionViewItem &option)
{
    const bool selected = option.state & QStyle::State_Selected;
    if (!selected && !(option.state & QStyle::State_MouseOver))
        return;
    const QColor back = option.palette.color(QPalette::Base);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(selected ? AppStyle::blend(back, option.palette.color(QPalette::Highlight), 0.7)
                               : AppStyle::blend(back, option.palette.color(QPalette::Text), 0.05));
    painter->drawRoundedRect(QRectF(option.rect).adjusted(0, 1, 0, -1), 7, 7);
    painter->restore();
}
