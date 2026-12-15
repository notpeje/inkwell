#include "ui/SearchResultDelegate.h"

#include <QPainter>

#include <algorithm>

namespace {

QColor translucent(QColor c, int alpha)
{
    c.setAlpha(alpha);
    return c;
}

} // namespace

SearchResultDelegate::SearchResultDelegate(QObject *parent)
    : PaintedItemDelegate(parent)
{
}

QSize SearchResultDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    // Même hauteur pour toutes les lignes (fichiers compris) : la vue peut les supposer
    // uniformes, ce qui la rend rapide avec des milliers de résultats.
    const QSize base = QStyledItemDelegate::sizeHint(option, index);
    const int height = std::max(base.height(), QFontMetrics(m_font).height() + 8);
    return {base.width(), height};
}

void SearchResultDelegate::paintFile(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index)
{
    const QString path = index.data(FileRole).toString();
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    const QString name = path.mid(slash + 1);
    const bool selected = option.state & QStyle::State_Selected;
    const QColor text = option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
    const QFontMetrics &fm = option.fontMetrics;
    QRect area = option.rect.adjusted(4, 0, -10, 0);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const QString count = QString::number(index.data(CountRole).toInt());
    const int pillHeight = fm.height() + 2;
    const int pillWidth = std::max(pillHeight, fm.horizontalAdvance(count) + 14);
    const QRectF pill(area.right() - pillWidth, area.top() + (area.height() - pillHeight) / 2.0, pillWidth, pillHeight);
    painter->setPen(Qt::NoPen);
    painter->setBrush(translucent(text, 26));
    painter->drawRoundedRect(pill, pillHeight / 2.0, pillHeight / 2.0);
    painter->setFont(option.font);
    painter->setPen(translucent(text, 170));
    painter->drawText(pill, Qt::AlignCenter, count);
    area.setRight(int(pill.left()) - 8);

    QFont bold = option.font;
    bold.setBold(true);
    const QFontMetrics boldMetrics(bold);
    painter->setFont(bold);
    painter->setPen(text);
    painter->drawText(area, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                      boldMetrics.elidedText(name, Qt::ElideMiddle, area.width()));
    area.setLeft(area.left() + boldMetrics.horizontalAdvance(name) + 8);
    if (slash > 0 && area.width() > 30) {
        painter->setFont(option.font);
        painter->setPen(translucent(text, 120));
        painter->drawText(area, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                          fm.elidedText(path.left(slash), Qt::ElideMiddle, area.width()));
    }
    painter->restore();
}

void SearchResultDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    drawRoundedBackground(painter, option);
    if (!index.data(LineRole).isValid()) {
        paintFile(painter, option, index);
        return;
    }

    painter->save();
    painter->setClipRect(option.rect);
    painter->setFont(m_font);
    const QFontMetrics fm(m_font);
    const bool selected = option.state & QStyle::State_Selected;
    const QColor text = option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
    const QColor dim = translucent(text, 120);
    const int top = option.rect.top();
    const int height = option.rect.height();
    const int baseline = top + (height - fm.height()) / 2 + fm.ascent();
    int x = option.rect.left() + 4;

    // Numéro de ligne, aligné à droite sur 5 chiffres.
    const QString number = QString::number(index.data(LineRole).toInt());
    const int numberWidth = fm.horizontalAdvance(QStringLiteral("00000"));
    painter->setPen(dim);
    painter->drawText(x + numberWidth - fm.horizontalAdvance(number), baseline, number);
    x += numberWidth + fm.horizontalAdvance(QStringLiteral("  "));

    auto segment = [&](const QString &s, const QColor &background, bool strike) {
        if (s.isEmpty())
            return;
        const int w = fm.horizontalAdvance(s);
        if (background.isValid())
            painter->fillRect(QRect(x, top + 3, w, height - 6), background);
        QFont f = m_font;
        f.setStrikeOut(strike);
        painter->setFont(f);
        painter->setPen(text);
        painter->drawText(x, baseline, s);
        x += w;
    };

    const QVariant replacement = m_replacement ? m_replacement(index) : QVariant();
    segment(index.data(BeforeRole).toString(), QColor(), false);
    if (replacement.isValid()) {
        segment(index.data(MatchRole).toString(), translucent(m_theme.error, 90), true);
        segment(replacement.toString(), translucent(m_theme.string, 90), false);
    } else {
        segment(index.data(MatchRole).toString(), translucent(m_theme.findMatch, 90), false);
    }
    segment(index.data(AfterRole).toString(), QColor(), false);
    painter->restore();
}
