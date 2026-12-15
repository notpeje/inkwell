#include "ui/MailDelegate.h"

#include "mail/MailListModel.h"
#include "ui/AppStyle.h"
#include "ui/ShortDate.h"

#include <QPainter>

namespace {

constexpr int Padding = 7;
constexpr int LineGap = 2;
constexpr int DotColumn = 22;   // place du point des non lus, à gauche
constexpr int RightMargin = 10;

} // namespace

QSize MailDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const
{
    return {0, 2 * option.fontMetrics.height() + LineGap + 2 * Padding};
}

void MailDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    drawRoundedBackground(painter, option);

    const bool selected = option.state & QStyle::State_Selected;
    const bool unread = !index.data(MailListModel::SeenRole).toBool();
    const QColor text = option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
    const QColor dim = AppStyle::blend(option.palette.color(QPalette::Base), text, 0.6);
    const int height = option.fontMetrics.height();
    QRect line(option.rect.left() + DotColumn, option.rect.top() + Padding,
               option.rect.width() - DotColumn - RightMargin, height);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    if (unread) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(option.palette.color(QPalette::Accent));
        painter->drawEllipse(QPointF(option.rect.left() + DotColumn / 2.0, QRectF(line).center().y()), 3.5, 3.5);
    }
    const QString date = ShortDate::format(index.data(MailListModel::TimeRole).toDateTime());
    painter->setFont(option.font);
    painter->setPen(dim);
    painter->drawText(line, Qt::AlignRight | Qt::AlignVCenter, date);

    QFont fromFont = option.font;
    fromFont.setBold(unread);
    QRect from = line;
    from.setRight(line.right() - option.fontMetrics.horizontalAdvance(date) - RightMargin);
    painter->setFont(fromFont);
    painter->setPen(text);
    painter->drawText(from, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                      QFontMetrics(fromFont).elidedText(
                          index.siblingAtColumn(MailListModel::FromColumn).data().toString(), Qt::ElideRight, from.width()));

    line.translate(0, height + LineGap);
    painter->setFont(option.font);
    painter->setPen(dim);
    painter->drawText(line, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                      option.fontMetrics.elidedText(
                          index.siblingAtColumn(MailListModel::SubjectColumn).data().toString(), Qt::ElideRight, line.width()));
    painter->restore();
}
