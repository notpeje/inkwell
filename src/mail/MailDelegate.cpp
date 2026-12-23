#include "mail/MailDelegate.h"

#include "mail/MailListModel.h"

#include <QPainter>

void MailDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    drawRoundedBackground(painter, option);
    const bool seen = index.data(MailListModel::SeenRole).toBool();
    const QRect area = option.rect.adjusted(20, 6, -12, -6);
    const int lineHeight = area.height() / 2;
    const QRect top(area.left(), area.top(), area.width(), lineHeight);
    const QRect bottom(area.left(), area.top() + lineHeight, area.width(), lineHeight);
    const QColor text = option.palette.color(QPalette::Text);
    QColor muted = text;
    muted.setAlphaF(0.6f);
    if (!seen) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(option.palette.color(QPalette::Highlight));
        painter->drawEllipse(QPointF(option.rect.left() + 12, top.center().y() + 1), 3.5, 3.5);
    }
    const QString date = index.data(MailListModel::DateRole).toString();
    painter->setFont(option.font);
    painter->setPen(muted);
    painter->drawText(top, Qt::AlignRight | Qt::AlignVCenter, date);
    const int dateWidth = option.fontMetrics.horizontalAdvance(date) + 10;

    QFont who = option.font;
    who.setBold(!seen);
    painter->setFont(who);
    painter->setPen(text);
    const int whoWidth = top.width() - dateWidth;
    painter->drawText(QRect(top.left(), top.top(), whoWidth, top.height()), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                      QFontMetrics(who).elidedText(index.data(MailListModel::WhoRole).toString(), Qt::ElideRight, whoWidth));
    painter->setFont(option.font);
    painter->setPen(seen ? muted : text);
    const QString subject = (index.data(MailListModel::AnsweredRole).toBool() ? QStringLiteral("↩ ") : QString())
                            + index.data(MailListModel::SubjectRole).toString();
    painter->drawText(bottom, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                      option.fontMetrics.elidedText(subject, Qt::ElideRight, bottom.width()));
    painter->restore();
}

QSize MailDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const
{
    return {200, option.fontMetrics.height() * 2 + 20};
}
