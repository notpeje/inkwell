#include "notebook/TodoDelegate.h"

#include "notebook/TodoEditor.h"
#include "ui/AppStyle.h"

#include <QAbstractItemView>
#include <QCursor>
#include <QHelpEvent>
#include <QLineEdit>
#include <QListView>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>

namespace {

constexpr int Margin = 10;      // bord gauche et droit de la ligne
constexpr int Circle = 18;      // diamètre du rond
constexpr int Gap = 12;         // entre le rond et le texte, entre le texte et la date
constexpr int Action = 26;      // côté d'une icône d'action (crayon, corbeille)
constexpr int Actions = 2 * Action + 4;

QFont tagFont(const QFont &base)
{
    QFont font = base;
    font.setPointSizeF(base.pointSizeF() * 0.8);
    font.setWeight(QFont::DemiBold);
    return font;
}

bool isDone(const QModelIndex &index)
{
    return index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
}

} // namespace

void TodoDelegate::setColors(const QColor &accent, const QColor &dim)
{
    m_accent = accent;
    m_dim = dim;
}

QString TodoDelegate::dateText(const QDate &date)
{
    if (!date.isValid())
        return {};
    return date.toString(QStringLiteral("dd/MM/yyyy"));
}

QString TodoDelegate::label(const QModelIndex &index)
{
    const QString created = dateText(index.data(CreatedRole).toDate());
    if (!isDone(index))
        return created;
    // Faite : début et fin.
    const QString done = dateText(index.data(DoneAtRole).toDate());
    if (created.isEmpty() || done.isEmpty())
        return created.isEmpty() ? done : created;
    return created + QStringLiteral(" → ") + done;
}

QRect TodoDelegate::partRect(const QRect &row, Part part)
{
    const int y = row.center().y() + 1;
    switch (part) {
    case Part::Circle:
        return {row.left() + Margin, y - Circle / 2, Circle, Circle};
    case Part::Delete:
        return {row.right() - Margin + 4 - Action, y - Action / 2, Action, Action};
    case Part::Edit:
        return {row.right() - Margin + 4 - 2 * Action - 4, y - Action / 2, Action, Action};
    case Part::Tag:
    case Part::None:
        break;
    }
    return {};
}

QRect TodoDelegate::tagRect(const QStyleOptionViewItem &option, const QString &tag)
{
    if (tag.isEmpty())
        return {};
    const QFontMetrics metrics(tagFont(option.font));
    const int height = metrics.height() + 4;
    const int left = partRect(option.rect, Part::Circle).right() + Gap;
    return {left, option.rect.center().y() + 1 - height / 2, tagWidth(option.font, tag), height};
}

int TodoDelegate::tagWidth(const QFont &font, const QString &tag)
{
    return tag.isEmpty() ? 0 : QFontMetrics(tagFont(font)).horizontalAdvance(tag) + 14;
}

QColor TodoDelegate::tagColor(const QString &tag) const
{
    if (m_tagColors.isEmpty())
        return m_accent;
    return m_tagColors.at(int(qHash(tag.toCaseFolded(), 0) % size_t(m_tagColors.size())));
}

TodoDelegate::Part TodoDelegate::partAt(const QRect &row, const QPoint &pos)
{
    for (const Part part : {Part::Circle, Part::Edit, Part::Delete})
        if (partRect(row, part).adjusted(-4, -4, 4, 4).contains(pos))
            return part;
    return Part::None;
}

QRect TodoDelegate::textRect(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QFont small = option.font;
    small.setPointSizeF(small.pointSizeF() * 0.85);
    const int dateWidth = QFontMetrics(small).horizontalAdvance(label(index));
    QRect r = option.rect;
    const int column = std::max(m_tagColumn, tagWidth(option.font, index.data(TagRole).toString()));
    r.setLeft(circleRect(option.rect).right() + Gap + (column > 0 ? column + 10 : 0));
    r.setRight(option.rect.right() - Margin - Actions - Gap - (dateWidth > 0 ? dateWidth + Gap : 0));
    return r;
}

QSize TodoDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    const QSize base = PaintedItemDelegate::sizeHint(option, index);
    return {base.width(), std::max(RowHeight, QFontMetrics(option.font).height() + 16)};
}

void TodoDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    const bool done = isDone(index);
    const QColor text = opt.palette.color(QPalette::Text);
    const QColor accent = m_accent.isValid() ? m_accent : opt.palette.color(QPalette::Highlight);
    const QColor dim = m_dim.isValid() ? m_dim : AppStyle::blend(opt.palette.color(QPalette::Base), text, 0.55);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    drawRoundedBackground(painter, opt);

    // Filet sous la ligne, sauf la dernière affichée (une recherche en cache).
    bool last = true;
    const auto *list = qobject_cast<const QListView *>(opt.widget);
    for (int row = index.row() + 1; row < index.model()->rowCount(index.parent()) && last; ++row)
        last = list && list->isRowHidden(row);
    if (!last) {
        painter->setPen(QPen(AppStyle::blend(opt.palette.color(QPalette::Base), text, 0.08), 1));
        const int y = opt.rect.bottom();
        painter->drawLine(opt.rect.left() + Margin + Circle + Gap, y, opt.rect.right() - Margin, y);
    }

    // Rond : vide à faire, plein et coché une fois fait.
    const QRectF circle = QRectF(circleRect(opt.rect)).adjusted(0.75, 0.75, -0.75, -0.75);
    if (done) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(AppStyle::blend(opt.palette.color(QPalette::Base), accent, 0.75));
        painter->drawEllipse(circle);
        QPainterPath tick;
        tick.moveTo(circle.left() + circle.width() * 0.28, circle.top() + circle.height() * 0.52);
        tick.lineTo(circle.left() + circle.width() * 0.44, circle.top() + circle.height() * 0.68);
        tick.lineTo(circle.left() + circle.width() * 0.73, circle.top() + circle.height() * 0.34);
        painter->setPen(QPen(opt.palette.color(QPalette::Base), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(tick);
    } else {
        const bool hover = opt.state & QStyle::State_MouseOver;
        painter->setPen(QPen(hover ? accent : AppStyle::blend(opt.palette.color(QPalette::Base), text, 0.45), 1.5));
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(circle);
    }

    // Tag en pastille, estompé une fois fait.
    const QString tag = index.data(TagRole).toString();
    if (!tag.isEmpty()) {
        const QRect pill = tagRect(opt, tag);
        const QColor color = done ? dim : tagColor(tag);
        const QColor base = opt.palette.color(QPalette::Base);
        painter->setPen(Qt::NoPen);
        painter->setBrush(AppStyle::blend(base, color, done ? 0.12 : 0.22));
        painter->drawRoundedRect(QRectF(pill), pill.height() / 2.0, pill.height() / 2.0);
        painter->setFont(tagFont(opt.font));
        painter->setPen(done ? dim : AppStyle::blend(color, opt.palette.color(QPalette::Text), 0.15));
        painter->drawText(pill, Qt::AlignCenter, tag);
    }

    // Texte, barré et estompé une fois fait.
    QFont font = opt.font;
    font.setStrikeOut(done);
    painter->setFont(font);
    painter->setPen(done ? dim : text);
    const QRect textArea = textRect(opt, index);
    painter->drawText(textArea, Qt::AlignVCenter | Qt::AlignLeft,
                      QFontMetrics(font).elidedText(opt.text, Qt::ElideRight, textArea.width()));

    // Date à droite.
    const QString date = label(index);
    if (!date.isEmpty()) {
        QFont small = opt.font;
        small.setPointSizeF(small.pointSizeF() * 0.85);
        painter->setFont(small);
        painter->setPen(dim);
        painter->drawText(opt.rect.adjusted(0, 0, -Margin - Actions - Gap, 0), Qt::AlignVCenter | Qt::AlignRight, date);
    }
    if (opt.state & (QStyle::State_MouseOver | QStyle::State_Selected))
        drawActions(painter, opt, dim);
    painter->restore();
}

void TodoDelegate::drawActions(QPainter *painter, const QStyleOptionViewItem &option, const QColor &idle) const
{
    // Icône sous la souris en couleur d'accent, sur un fond rond léger.
    QPoint mouse(-1, -1);
    if (const auto *view = qobject_cast<const QAbstractItemView *>(option.widget))
        mouse = view->viewport()->mapFromGlobal(QCursor::pos());
    const Part hovered = option.state & QStyle::State_MouseOver ? partAt(option.rect, mouse) : Part::None;
    const QColor accent = m_accent.isValid() ? m_accent : option.palette.color(QPalette::Highlight);
    const QColor base = option.palette.color(QPalette::Base);
    for (const Part part : {Part::Edit, Part::Delete}) {
        const QRectF r = partRect(option.rect, part);
        const bool hot = part == hovered;
        if (hot) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(AppStyle::blend(base, part == Part::Delete ? QColor(0xe0, 0x5a, 0x5a) : accent, 0.18));
            painter->drawRoundedRect(r, 6, 6);
        }
        const QColor ink = hot ? (part == Part::Delete ? QColor(0xe8, 0x70, 0x70) : accent) : idle;
        painter->setPen(QPen(ink, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->setBrush(Qt::NoBrush);
        const QPointF c = r.center();
        if (part == Part::Edit) {   // crayon penché
            QPainterPath pencil;
            pencil.moveTo(c + QPointF(-5, 5));
            pencil.lineTo(c + QPointF(-4.5, 2));
            pencil.lineTo(c + QPointF(3, -5.5));
            pencil.lineTo(c + QPointF(5.5, -3));
            pencil.lineTo(c + QPointF(-2, 4.5));
            pencil.closeSubpath();
            painter->drawPath(pencil);
            painter->drawLine(c + QPointF(1, -3.5), c + QPointF(3.5, -1));
        } else {   // corbeille
            painter->drawLine(c + QPointF(-6, -4), c + QPointF(6, -4));
            painter->drawLine(c + QPointF(-2, -6), c + QPointF(2, -6));
            QPainterPath bin;
            bin.moveTo(c + QPointF(-4.5, -4));
            bin.lineTo(c + QPointF(-3.5, 6));
            bin.lineTo(c + QPointF(3.5, 6));
            bin.lineTo(c + QPointF(4.5, -4));
            painter->drawPath(bin);
            painter->drawLine(c + QPointF(-1.2, -1.5), c + QPointF(-1, 3.5));
            painter->drawLine(c + QPointF(1.2, -1.5), c + QPointF(1, 3.5));
        }
    }
}

QWidget *TodoDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &) const
{
    auto *editor = new TodoEditor(parent);   // à la vue, qui le détruit en le fermant
    editor->setFont(option.font);
    editor->setTagWidth(std::max(m_tagColumn, tagWidth(option.font, QStringLiteral("MMMMMM"))) + 8);
    connect(editor, &TodoEditor::finished, this, [this, editor](bool commit) {
        auto *self = const_cast<TodoDelegate *>(this);
        if (commit)
            Q_EMIT self->commitData(editor);
        Q_EMIT self->closeEditor(editor, QAbstractItemDelegate::NoHint);
    });
    return editor;
}

void TodoDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    if (auto *todo = qobject_cast<TodoEditor *>(editor)) {
        todo->tagField()->setText(index.data(TagRole).toString());
        todo->textField()->setText(index.data(Qt::DisplayRole).toString());
        todo->textField()->selectAll();
    }
}

void TodoDelegate::setModelData(QWidget *editor, QAbstractItemModel *, const QModelIndex &index) const
{
    if (auto *todo = qobject_cast<TodoEditor *>(editor))
        Q_EMIT taskEdited(index.data(IdRole).toString(), todo->textField()->text(), todo->tagField()->text());
}

bool TodoDelegate::eventFilter(QObject *object, QEvent *event)
{
    if (qobject_cast<TodoEditor *>(object))
        return false;   // TodoEditor gère seul ses touches et sa sortie
    return PaintedItemDelegate::eventFilter(object, event);
}

void TodoDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                                        const QModelIndex &index) const
{
    // Du début de la pastille à la fin du texte : tag puis texte, à leur place.
    const QRect r = textRect(option, index);
    const int left = circleRect(option.rect).right() + Gap - 4;
    const int height = std::min(option.rect.height() - 6, editor->sizeHint().height());
    editor->setGeometry(left, option.rect.center().y() - height / 2 + 1, r.right() - left, height);
}

bool TodoDelegate::helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &option,
                             const QModelIndex &index)
{
    if (event->type() != QEvent::ToolTip || !index.isValid())
        return PaintedItemDelegate::helpEvent(event, view, option, index);
    if (tagRect(option, index.data(TagRole).toString()).contains(event->pos())) {
        QToolTip::showText(event->globalPos(), tr("Changer le tag"), view);
        return true;
    }
    switch (partAt(option.rect, event->pos())) {
    case Part::Edit:
        QToolTip::showText(event->globalPos(), tr("Modifier (F2 ou double-clic)"), view);
        return true;
    case Part::Delete:
        QToolTip::showText(event->globalPos(), tr("Supprimer (suppr)"), view);
        return true;
    case Part::Circle:
        QToolTip::showText(event->globalPos(), isDone(index) ? tr("Remettre à faire") : tr("Marquer comme faite (espace)"), view);
        return true;
    case Part::Tag:
    case Part::None:
        break;
    }
    const QLocale locale;
    QStringList lines;
    if (const QDate created = index.data(CreatedRole).toDate(); created.isValid())
        lines << tr("Créée le %1").arg(locale.toString(created, QLocale::LongFormat));
    if (const QDate doneAt = index.data(DoneAtRole).toDate(); doneAt.isValid() && isDone(index))
        lines << tr("Faite le %1").arg(locale.toString(doneAt, QLocale::LongFormat));
    if (lines.isEmpty())
        return false;
    QToolTip::showText(event->globalPos(), lines.join(QLatin1Char('\n')), view);
    return true;
}

bool TodoDelegate::editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                               const QModelIndex &index)
{
    const auto type = event->type();
    if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease
        || type == QEvent::MouseButtonDblClick) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        Part part = partAt(option.rect, mouse->position().toPoint());
        if (part == Part::None && tagRect(option, index.data(TagRole).toString()).contains(mouse->position().toPoint()))
            part = Part::Tag;
        if (mouse->button() != Qt::LeftButton || part == Part::None)
            return false;
        if (type == QEvent::MouseButtonRelease) {
            if (part == Part::Circle)
                model->setData(index, isDone(index) ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
            else if (part == Part::Edit)
                Q_EMIT editRequested(index);
            else if (part == Part::Tag)
                Q_EMIT tagRequested(index);
            else
                Q_EMIT deleteRequested(index);
        }
        return true;   // ni sélection ni modification sur le rond ou les icônes
    }
    return PaintedItemDelegate::editorEvent(event, model, option, index);   // espace : coche
}
