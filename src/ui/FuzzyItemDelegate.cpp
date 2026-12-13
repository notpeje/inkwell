#include "ui/FuzzyItemDelegate.h"

#include <QApplication>
#include <QPainter>
#include <QTextLayout>

namespace {

constexpr int Margin = 8;
constexpr int Spacing = 2;

QFont smallFont(const QFont &font)
{
    QFont f = font;
    f.setPointSizeF(font.pointSizeF() > 0 ? font.pointSizeF() * 0.85 : 8.0);
    return f;
}

// Texte sur une ligne, lettres trouvées en gras et en couleur, coupé « … » à droite.
void drawMatched(QPainter *painter, const QRect &rect, const QFont &font, const QString &text,
                 const QList<int> &matches, const QColor &color, const QColor &matchColor)
{
    const QString elided = QFontMetrics(font).elidedText(text, Qt::ElideMiddle, rect.width());
    QTextLayout layout(elided, font);
    QList<QTextLayout::FormatRange> formats;
    if (elided == text) {   // texte coupé : positions perdues, pas de surlignage
        QTextCharFormat strong;
        strong.setFontWeight(QFont::Bold);
        strong.setForeground(matchColor);
        for (int pos : matches) {
            if (pos >= 0 && pos < text.size())
                formats << QTextLayout::FormatRange{pos, 1, strong};
        }
    }
    layout.setFormats(formats);
    layout.beginLayout();
    QTextLine line = layout.createLine();
    if (line.isValid())
        line.setLineWidth(rect.width() + QFontMetrics(font).horizontalAdvance(QLatin1Char('M')));
    layout.endLayout();
    painter->setPen(color);
    const int y = rect.top() + (rect.height() - QFontMetrics(font).height()) / 2;
    layout.draw(painter, QPointF(rect.left(), y));
}

} // namespace

FuzzyItemDelegate::FuzzyItemDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QSize FuzzyItemDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    int height = QFontMetrics(option.font).height() + 2 * Spacing + 4;
    if (!index.data(DetailRole).toString().isEmpty())
        height += QFontMetrics(smallFont(option.font)).height() + Spacing;
    return {option.rect.width(), height};
}

void FuzzyItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    opt.text.clear();   // le fond (sélection, survol) par le style, le texte ici
    const QWidget *widget = option.widget;
    QStyle *style = widget ? widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);

    const bool selected = option.state & QStyle::State_Selected;
    const QPalette &pal = option.palette;
    const QColor text = pal.color(selected ? QPalette::HighlightedText : QPalette::Text);
    const QColor match = selected ? text : pal.color(QPalette::Link);
    QColor dim = text;
    dim.setAlphaF(0.6);

    painter->save();
    const QRect area = option.rect.adjusted(Margin, Spacing + 2, -Margin, -Spacing);
    const QFont small = smallFont(option.font);
    const int mainHeight = QFontMetrics(option.font).height();
    QRect mainRect(area.left(), area.top(), area.width(), mainHeight);

    const QString shortcut = index.data(ShortcutRole).toString();
    if (!shortcut.isEmpty()) {
        const int width = QFontMetrics(small).horizontalAdvance(shortcut);
        painter->setFont(small);
        painter->setPen(dim);
        painter->drawText(QRect(mainRect.right() - width, mainRect.top(), width, mainHeight),
                          Qt::AlignRight | Qt::AlignVCenter, shortcut);
        mainRect.setRight(mainRect.right() - width - 2 * Margin);
    }
    drawMatched(painter, mainRect, option.font, index.data(Qt::DisplayRole).toString(),
                index.data(TextMatchesRole).value<QList<int>>(), text, match);

    const QString detail = index.data(DetailRole).toString();
    if (!detail.isEmpty()) {
        const QRect detailRect(area.left(), mainRect.bottom() + Spacing, area.width(),
                               QFontMetrics(small).height());
        drawMatched(painter, detailRect, small, detail, index.data(DetailMatchesRole).value<QList<int>>(), dim,
                    match);
    }
    painter->restore();
}
