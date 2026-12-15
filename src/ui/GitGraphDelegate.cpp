#include "ui/GitGraphDelegate.h"

#include "git/GitLogModel.h"
#include "ui/AppStyle.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>

GitGraphDelegate::GitGraphDelegate(QObject *parent)
    : PaintedItemDelegate(parent)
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
    size.setHeight(std::max(size.height(), option.fontMetrics.height() + 12));
    return size;
}

void GitGraphDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const auto *model = qobject_cast<const GitLogModel *>(index.model());
    if (!model || index.column() != GitLogModel::DescriptionColumn) {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }
    drawRoundedBackground(painter, option);

    const GitGraphLayout::Row &row = model->layoutRow(index.row());
    const GitLog::Commit &commit = model->commit(index.row());
    const QRect r = option.rect.adjusted(4, 0, -10, 0);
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

    // Date à droite, puis badges et sujet dans la place qui reste.
    const bool selected = option.state & QStyle::State_Selected;
    const QColor textColor = option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
    // Sujets alignés sur le graphe le plus large (au plus MaxAlignedLanes voies : au-delà,
    // chaque ligne garde sa propre largeur).
    const int lanes = std::max({row.width, std::min(model->graphWidth(), MaxAlignedLanes), 1});
    int left = r.left() + LaneWidth * lanes + 4;
    QFont font = option.font;
    const QColor back = option.palette.color(QPalette::Base);
    const QString date = index.siblingAtColumn(GitLogModel::DateColumn).data().toString();
    int right = r.right();
    if (!date.isEmpty()) {
        painter->setFont(font);
        painter->setPen(AppStyle::blend(back, textColor, 0.5));
        painter->drawText(r, Qt::AlignVCenter | Qt::AlignRight, date);
        right -= option.fontMetrics.horizontalAdvance(date) + 12;
    }
    for (const Badge &b : badgeList) {
        const QFontMetrics &bfm = option.fontMetrics;
        const QString text = b.kind == Badge::Tag ? QStringLiteral("◆ ") + b.text : b.text;
        const int width = bfm.horizontalAdvance(text) + 12;
        if (left + width > right)
            break;
        const QColor color = b.kind == Badge::Tag      ? m_theme.string
                             : b.kind == Badge::Remote ? m_theme.comment
                                                       : dot;
        QColor fill = color;
        fill.setAlpha(b.head ? 70 : 35);
        const QRectF box(left, mid - bfm.height() / 2.0 - 1, width, bfm.height() + 2);
        painter->setPen(Qt::NoPen);
        painter->setBrush(fill);
        painter->drawRoundedRect(box, 6, 6);
        painter->setFont(font);
        painter->setPen(textColor);
        painter->drawText(box, Qt::AlignCenter, text);
        left += width + 6;
    }
    // Modifications en cours : sujet en italique.
    font.setItalic(model->isWorkingRow(index.row()));
    painter->setFont(font);
    painter->setPen(textColor);
    const QRect textRect(left, r.top(), std::max(0, right - left), r.height());
    painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                      QFontMetrics(font).elidedText(commit.subject, Qt::ElideRight, textRect.width()));
    painter->restore();
}
