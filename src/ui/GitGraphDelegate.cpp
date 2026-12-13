#include "ui/GitGraphDelegate.h"

#include "git/GitLogModel.h"

#include <QApplication>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

GitGraphDelegate::GitGraphDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
    setTheme(Theme::dark());
}

void GitGraphDelegate::setTheme(const Theme &theme)
{
    m_theme = theme;
    m_lanes = {theme.keyword, theme.string, theme.number, theme.definition,
               theme.preprocessor, theme.error, theme.operatorColor, theme.highlight};
}

QColor GitGraphDelegate::laneColor(int color) const
{
    return m_lanes.at(color % m_lanes.size());
}

QList<GitGraphDelegate::Badge> GitGraphDelegate::badges(const QStringList &refs)
{
    QList<Badge> list;
    for (QString ref : refs) {
        Badge badge;
        if (ref.startsWith(QLatin1String("HEAD -> "))) {
            badge.head = true;
            ref = ref.mid(8);
        }
        if (ref == QLatin1String("HEAD")) {
            badge.kind = Badge::Head;
            badge.text = ref;
        } else if (ref.startsWith(QLatin1String("refs/heads/"))) {
            badge.kind = Badge::Branch;
            badge.text = ref.mid(11);
        } else if (ref.startsWith(QLatin1String("refs/remotes/"))) {
            if (ref.endsWith(QLatin1String("/HEAD")))
                continue;   // origin/HEAD : redit seulement la branche par défaut
            badge.kind = Badge::Remote;
            badge.text = ref.mid(13);
        } else if (ref.startsWith(QLatin1String("tag: "))) {
            badge.kind = Badge::Tag;
            badge.text = ref.mid(5);
            if (badge.text.startsWith(QLatin1String("refs/tags/")))
                badge.text = badge.text.mid(10);
        } else {
            badge.text = ref.startsWith(QLatin1String("refs/")) ? ref.mid(5) : ref;
        }
        list << badge;
    }
    return list;
}

QSize GitGraphDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QSize size = QStyledItemDelegate::sizeHint(option, index);
    size.setHeight(std::max(size.height(), option.fontMetrics.height() + 8));
    return size;
}

void GitGraphDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const auto *model = qobject_cast<const GitLogModel *>(index.model());
    if (!model || index.column() != GitLogModel::DescriptionColumn) {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }
    // Fond et sélection par le style, sans texte.
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    opt.text.clear();
    const QWidget *widget = option.widget;
    QStyle *style = widget ? widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);

    const GitGraphLayout::Row &row = model->layoutRow(index.row());
    const GitLog::Commit &commit = model->commit(index.row());
    const QRect r = option.rect;
    const qreal top = r.top();
    const qreal bottom = r.bottom() + 1;
    const qreal mid = (top + bottom) / 2.0;
    auto x = [&](int column) { return r.left() + LaneWidth * column + LaneWidth / 2.0; };

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setClipRect(r);
    for (const GitGraphLayout::Segment &s : row.segments) {
        painter->setPen(QPen(laneColor(s.color), 2.0));
        QPainterPath path;
        switch (s.kind) {
        case GitGraphLayout::Segment::Through:
            path.moveTo(x(s.from), top);
            path.lineTo(x(s.from), bottom);
            break;
        case GitGraphLayout::Segment::In:
            path.moveTo(x(s.from), top);
            path.cubicTo(x(s.from), mid, x(row.column), top, x(row.column), mid);
            break;
        case GitGraphLayout::Segment::Out:
            path.moveTo(x(row.column), mid);
            path.cubicTo(x(row.column), bottom, x(s.to), mid, x(s.to), bottom);
            break;
        }
        painter->drawPath(path);
    }
    // Pastille du commit ; creuse pour le commit de HEAD.
    const QList<Badge> badgeList = badges(commit.refs);
    const bool isHead = std::any_of(badgeList.begin(), badgeList.end(),
                                    [](const Badge &b) { return b.head || b.kind == Badge::Head; });
    const QColor dot = laneColor(row.color);
    painter->setPen(QPen(dot, 2.0));
    painter->setBrush(isHead ? m_theme.background : dot);
    painter->drawEllipse(QPointF(x(row.column), mid), 4.0, 4.0);

    // Badges puis sujet.
    const bool selected = option.state & QStyle::State_Selected;
    const QColor textColor = option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
    // Sujets alignés sur le graphe le plus large (au plus MaxAlignedLanes voies : au-delà,
    // chaque ligne garde sa propre largeur).
    const int lanes = std::max({row.width, std::min(model->graphWidth(), MaxAlignedLanes), 1});
    int left = r.left() + LaneWidth * lanes + 4;
    QFont font = option.font;
    const QFontMetrics fm(font);
    for (const Badge &b : badgeList) {
        QFont badgeFont = font;
        badgeFont.setBold(b.head);
        const QFontMetrics bfm(badgeFont);
        const QString text = b.kind == Badge::Tag ? QStringLiteral("◆ ") + b.text : b.text;
        const int width = bfm.horizontalAdvance(text) + 10;
        if (left + width > r.right())
            break;
        const QColor color = b.kind == Badge::Tag      ? m_theme.string
                             : b.kind == Badge::Remote ? m_theme.comment
                                                       : dot;
        QColor fill = color;
        fill.setAlpha(b.head ? 90 : 45);
        const QRectF box(left, mid - bfm.height() / 2.0 - 1, width, bfm.height() + 2);
        painter->setPen(QPen(color, 1.0));
        painter->setBrush(fill);
        painter->drawRoundedRect(box, 3, 3);
        painter->setFont(badgeFont);
        painter->setPen(textColor);
        painter->drawText(box, Qt::AlignCenter, text);
        left += width + 4;
    }
    // Modifications en cours : sujet en italique.
    font.setItalic(model->isWorkingRow(index.row()));
    painter->setFont(font);
    painter->setPen(textColor);
    const QRect textRect(left, r.top(), std::max(0, r.right() - left), r.height());
    painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                      QFontMetrics(font).elidedText(commit.subject, Qt::ElideRight, textRect.width()));
    painter->restore();
}
