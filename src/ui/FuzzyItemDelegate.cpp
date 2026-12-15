#include "ui/FuzzyItemDelegate.h"

#include "ui/AppStyle.h"

#include <QPainter>
#include <QTextLayout>

namespace {

constexpr int Margin = 10;
constexpr int Padding = 7;            // au-dessus et au-dessous du texte
constexpr int MinDetailWidth = 40;    // en dessous, le détail n'est pas montré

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
    : PaintedItemDelegate(parent)
{
}

QSize FuzzyItemDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const
{
    return {option.rect.width(), QFontMetrics(option.font).height() + 2 * Padding};
}

void FuzzyItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    drawRoundedBackground(painter, option);

    const bool selected = option.state & QStyle::State_Selected;
    const QPalette &pal = option.palette;
    const QColor text = pal.color(selected ? QPalette::HighlightedText : QPalette::Text);
    const QColor match = pal.color(QPalette::Accent);
    const QColor dim = AppStyle::blend(pal.color(QPalette::Base), text, 0.5);

    painter->save();
    QRect area = option.rect.adjusted(Margin, 0, -Margin, 0);
    const QFont small = smallFont(option.font);

    const QString shortcut = index.data(ShortcutRole).toString();
    if (!shortcut.isEmpty()) {
        const int width = QFontMetrics(small).horizontalAdvance(shortcut);
        painter->setFont(small);
        painter->setPen(dim);
        painter->drawText(area, Qt::AlignRight | Qt::AlignVCenter, shortcut);
        area.setRight(area.right() - width - 2 * Margin);
    }
    const QString name = index.data(Qt::DisplayRole).toString();
    drawMatched(painter, area, option.font, name, index.data(TextMatchesRole).value<QList<int>>(), text, match);

    // Détail à la suite du nom, dans la place qui reste (gras : un peu plus large).
    const QString detail = index.data(DetailRole).toString();
    QFont bold = option.font;
    bold.setBold(true);
    area.setLeft(area.left() + QFontMetrics(bold).horizontalAdvance(name) + Margin);
    if (!detail.isEmpty() && area.width() > MinDetailWidth)
        drawMatched(painter, area, small, detail, index.data(DetailMatchesRole).value<QList<int>>(), dim, match);
    painter->restore();
}
