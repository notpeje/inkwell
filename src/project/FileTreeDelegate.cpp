#include "project/FileTreeDelegate.h"

#include "project/GitStatusProxy.h"
#include "ui/AppStyle.h"

#include <QFileSystemModel>
#include <QPainter>

namespace {

constexpr int DotSize = 6;
constexpr int DotColumn = 20;   // place gardée à droite du nom

} // namespace

FileTreeDelegate::FileTreeDelegate(const GitStatusProxy *status, QObject *parent)
    : QStyledItemDelegate(parent)
    , m_status(status)
{
}

void FileTreeDelegate::initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const
{
    QStyledItemDelegate::initStyleOption(option, index);
    const QString path = index.data(QFileSystemModel::FilePathRole).toString();
    const QColor back = option->palette.color(QPalette::Base);
    // Couleur du thème, pas celle de ForegroundRole que la classe de base vient de poser.
    QColor text = QPalette().color(QPalette::Text);
    if (m_status->kindOf(path) == GitStatusProxy::Kind::Ignored)
        text = AppStyle::blend(back, text, 0.4);
    else if (path != m_currentFile)
        text = AppStyle::blend(back, text, 0.72);
    option->palette.setColor(QPalette::Text, text);
}

void FileTreeDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem name(option);
    name.rect.setRight(option.rect.right() - DotColumn);
    QStyledItemDelegate::paint(painter, name, index);

    const GitStatusProxy::Kind kind = m_status->kindOf(index.data(QFileSystemModel::FilePathRole).toString());
    if (kind == GitStatusProxy::Kind::None || kind == GitStatusProxy::Kind::Ignored)
        return;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_status->colorFor(kind));
    const QPointF center(option.rect.right() - DotColumn / 2.0, QRectF(option.rect).center().y());
    painter->drawEllipse(center, DotSize / 2.0, DotSize / 2.0);
    painter->restore();
}
