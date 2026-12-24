#include "opencode/AgentTree.h"

#include "ui/AppStyle.h"
#include "ui/ToolTip.h"

#include <QContextMenuEvent>
#include <QFileInfo>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMenu>
#include <QPainter>
#include <QStyledItemDelegate>

namespace {

constexpr int PathRole = Qt::UserRole;
constexpr int EditableRole = Qt::UserRole + 1;   // peut être renommé ou jeté

// La sélection est peinte par drawRow, sur toute la largeur.
class RowDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        option->state &= ~(QStyle::State_Selected | QStyle::State_HasFocus);
    }
};

} // namespace

AgentTree::AgentTree(QWidget *parent)
    : QTreeWidget(parent)
{
    setColumnCount(2);
    setHeaderHidden(true);
    header()->setStretchLastSection(false);
    header()->setSectionResizeMode(0, QHeaderView::Stretch);
    header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    setRootIsDecorated(false);
    setIndentation(10);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setExpandsOnDoubleClick(false);
    AppStyle::setAiry(this);
    setItemDelegate(new RowDelegate(this));
    const auto open = [this](QTreeWidgetItem *item) {
        if (const QString path = item->data(0, PathRole).toString(); !path.isEmpty())
            Q_EMIT opened(path);
    };
    connect(this, &QTreeWidget::itemClicked, this, open);
    connect(this, &QTreeWidget::itemActivated, this, open);
}

QIcon AgentTree::glyph(bool chief, const QColor &color, qreal ratio)
{
    QPixmap pixmap(QSize(16, 16) * ratio);
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, 1.3));
    if (chief) {   // un agent au-dessus de deux autres
        painter.drawEllipse(QPointF(8, 3.5), 2.2, 2.2);
        painter.drawEllipse(QPointF(3.5, 12.5), 2.2, 2.2);
        painter.drawEllipse(QPointF(12.5, 12.5), 2.2, 2.2);
        painter.drawLine(QPointF(7, 5.6), QPointF(4.6, 10.4));
        painter.drawLine(QPointF(9, 5.6), QPointF(11.4, 10.4));
    } else {
        painter.drawEllipse(QPointF(8, 8), 2.6, 2.6);
    }
    return QIcon(pixmap);
}

QTreeWidgetItem *AgentTree::group(const QString &title)
{
    for (int i = 0; i < topLevelItemCount(); ++i) {
        if (topLevelItem(i)->text(0) == title)
            return topLevelItem(i);
    }
    auto *item = new QTreeWidgetItem(this, {title});   // propriété de l'arbre
    item->setFlags(Qt::ItemIsEnabled);
    item->setFirstColumnSpanned(true);
    item->setForeground(0, palette().color(QPalette::Accent));
    item->setExpanded(true);
    return item;
}

void AgentTree::setEntries(const QList<AgentCatalog::Entry> &entries)
{
    using Kind = AgentCatalog::Kind;
    m_entries = entries;
    clear();
    m_items.clear();
    const QColor color = AppStyle::blend(palette().color(QPalette::Base), palette().color(QPalette::Text), 0.6);
    group(tr("Partout"));
    // Les réglages ferment la liste, quel que soit leur projet.
    for (const bool settings : {false, true}) {
        for (const AgentCatalog::Entry &entry : entries) {
            if ((entry.kind != Kind::Agent) != settings)
                continue;
            const QString project = QFileInfo(entry.project).fileName();
            QString title = tr("Partout");
            QString name = entry.name;
            if (settings) {
                title = tr("Réglages");
                if (entry.kind != Kind::Setting)
                    name += entry.kind == Kind::Command ? tr(" (commande)") : tr(" (skill)");
                if (!project.isEmpty())
                    name += QStringLiteral(" · ") + project;
            } else if (!project.isEmpty()) {
                title = tr("Seulement dans %1").arg(project);
            }
            auto *item = new QTreeWidgetItem(group(title), {name});
            item->setData(0, PathRole, entry.path);
            item->setData(0, EditableRole, entry.kind == Kind::Agent || entry.kind == Kind::Command);
            item->setToolTip(0, ToolTip::plain(entry.agent.description.isEmpty()
                                                   ? entry.path : entry.agent.description + QLatin1Char('\n') + entry.path));
            item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
            item->setForeground(1, palette().color(QPalette::Accent));
            if (entry.kind == Kind::Agent)
                item->setIcon(0, glyph(entry.agent.isChief(), color, devicePixelRatioF()));
            if (entry.agent.disabled)
                item->setForeground(0, color);
            m_items.insert(entry.path, item);
        }
    }
    if (QTreeWidgetItem *everywhere = group(tr("Partout")); everywhere->childCount() == 0)
        (new QTreeWidgetItem(everywhere, {tr("aucun agent")}))->setFlags(Qt::NoItemFlags);
}

void AgentTree::changeEvent(QEvent *event)
{
    QTreeWidget::changeEvent(event);
    if (event->type() != QEvent::PaletteChange || m_items.isEmpty())
        return;
    // Titres et icônes gardent sinon les couleurs de l'appli précédente.
    const QList<AgentCatalog::Entry> entries = m_entries;
    setEntries(entries);
    setRunning(m_running);
    setCurrentPath(m_current);
}

void AgentTree::setCurrentPath(const QString &path)
{
    m_current = path;
    setCurrentItem(m_items.value(path));
    viewport()->update();
}

void AgentTree::setRunning(const QHash<QString, int> &running)
{
    m_running = running;
    for (auto it = m_items.cbegin(); it != m_items.cend(); ++it) {
        const int count = running.value(it.key());
        it.value()->setText(1, count > 0 ? QStringLiteral("● %1").arg(count) : QString());
    }
}

void AgentTree::drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    if (selectionModel()->isSelected(index)) {   // comme FileTree
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(AppStyle::blend(palette().color(QPalette::Base), palette().color(QPalette::Highlight), 0.7));
        const QRectF row(0, option.rect.top(), viewport()->width(), option.rect.height());
        painter->drawRoundedRect(row.adjusted(0, 1, 0, -1), 7, 7);
        painter->restore();
    }
    QTreeWidget::drawRow(painter, option, index);
}

void AgentTree::contextMenuEvent(QContextMenuEvent *event)
{
    const QTreeWidgetItem *item = itemAt(event->pos());   // coordonnées du viewport
    if (!item || !item->data(0, EditableRole).toBool())
        return;
    const QString path = item->data(0, PathRole).toString();
    QMenu menu(this);
    connect(menu.addAction(tr("Renommer…")), &QAction::triggered, this, [this, path] { Q_EMIT renameRequested(path); });
    connect(menu.addAction(tr("Mettre à la corbeille")), &QAction::triggered, this,
            [this, path] { Q_EMIT trashRequested(path); });
    menu.exec(event->globalPos());
}

void AgentTree::keyPressEvent(QKeyEvent *event)
{
    const QTreeWidgetItem *item = currentItem();
    if (item && item->data(0, EditableRole).toBool() && event->modifiers() == Qt::NoModifier) {
        const QString path = item->data(0, PathRole).toString();
        if (event->key() == Qt::Key_F2) {
            Q_EMIT renameRequested(path);
            return;
        }
        if (event->key() == Qt::Key_Delete) {
            Q_EMIT trashRequested(path);
            return;
        }
    }
    QTreeWidget::keyPressEvent(event);
}
