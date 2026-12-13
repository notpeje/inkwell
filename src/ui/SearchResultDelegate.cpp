#include "ui/SearchResultDelegate.h"

#include <QApplication>
#include <QPainter>

namespace {

QColor translucent(QColor c, int alpha)
{
    c.setAlpha(alpha);
    return c;
}

} // namespace

SearchResultDelegate::SearchResultDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QSize SearchResultDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    // Même hauteur pour toutes les lignes (fichiers compris) : la vue peut les supposer
    // uniformes, ce qui la rend rapide avec des milliers de résultats.
    const QSize base = QStyledItemDelegate::sizeHint(option, index);
    const int height = std::max(base.height(), QFontMetrics(m_font).height() + 4);
    return {base.width(), height};
}

void SearchResultDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    if (!index.data(LineRole).isValid()) {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }
    // Fond (sélection, survol) dessiné par le style, sans texte.
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    opt.text.clear();
    const QWidget *widget = option.widget;
    QStyle *style = widget ? widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);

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
            painter->fillRect(QRect(x, top + 1, w, height - 2), background);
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
