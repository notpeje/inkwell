#include "transfer/FilePane.h"

#include "ui/PanelButton.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QStyledItemDelegate>
#include <QTreeView>
#include <QVBoxLayout>

namespace {

// Lignes un peu plus hautes que celles du style.
class RowDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        return QStyledItemDelegate::sizeHint(option, index).grownBy({0, 4, 0, 4});
    }
};

} // namespace

FilePane::FilePane(const QString &title, QWidget *parent)
    : QWidget(parent)
    , m_header(new QHBoxLayout)
    , m_pathEdit(new QLineEdit(this))
    , m_view(new QTreeView(this))
    , m_placeholder(new QLabel(this))
{
    auto *label = new QLabel(title, this);
    QFont bold = label->font();
    bold.setBold(true);
    label->setFont(bold);
    auto *up = new PanelButton(PanelButton::Glyph::Up, tr("Dossier parent (Retour arrière)"), this);
    auto *refresh = new PanelButton(PanelButton::Glyph::Refresh, tr("Relire (F5)"), this);
    m_header->addWidget(label, 1);
    auto *pathLine = new QHBoxLayout;
    pathLine->addWidget(up);
    pathLine->addWidget(m_pathEdit, 1);
    pathLine->addWidget(refresh);

    m_view->setItemDelegate(new RowDelegate(m_view));
    m_view->setRootIsDecorated(false);
    m_view->setItemsExpandable(false);
    m_view->setUniformRowHeights(true);
    m_view->setSortingEnabled(true);
    m_view->sortByColumn(0, Qt::AscendingOrder);
    m_view->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->setFrameShape(QFrame::NoFrame);
    m_view->header()->setStretchLastSection(true);
    m_view->installEventFilter(this);
    m_placeholder->setAlignment(Qt::AlignCenter);
    m_placeholder->setWordWrap(true);
    m_placeholder->setTextFormat(Qt::PlainText);
    m_placeholder->setTextInteractionFlags(Qt::TextSelectableByMouse);   // commande ssh à recopier
    m_placeholder->setForegroundRole(QPalette::PlaceholderText);
    m_placeholder->hide();

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->addLayout(m_header);
    layout->addLayout(pathLine);
    layout->addWidget(m_view, 1);
    layout->addWidget(m_placeholder, 1);

    connect(up, &QAbstractButton::clicked, this, &FilePane::upRequested);
    connect(refresh, &QAbstractButton::clicked, this, &FilePane::refreshRequested);
    connect(m_pathEdit, &QLineEdit::returnPressed, this, [this] { Q_EMIT pathEntered(m_pathEdit->text().trimmed()); });
    connect(m_view, &QAbstractItemView::doubleClicked, this, &FilePane::activated);
    connect(m_view, &QWidget::customContextMenuRequested, this,
            [this](const QPoint &pos) { Q_EMIT menuRequested(m_view->viewport()->mapToGlobal(pos)); });
}

void FilePane::setPath(const QString &path)
{
    m_path = path;
    m_pathEdit->setText(path);
}

void FilePane::addButton(QWidget *button)
{
    m_header->addWidget(button);
}

void FilePane::setPlaceholder(const QString &text)
{
    m_placeholder->setText(text);
    m_placeholder->setVisible(!text.isEmpty());
    m_view->setVisible(text.isEmpty());
}

QString FilePane::placeholder() const
{
    return m_placeholder->text();
}

QModelIndexList FilePane::selectedRows() const
{
    return m_view->selectionModel() ? m_view->selectionModel()->selectedRows() : QModelIndexList();
}

bool FilePane::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_view && event->type() == QEvent::KeyPress) {
        switch (static_cast<QKeyEvent *>(event)->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (m_view->currentIndex().isValid())
                Q_EMIT activated(m_view->currentIndex());
            return true;
        case Qt::Key_Backspace:
            Q_EMIT upRequested();
            return true;
        case Qt::Key_F5:
            Q_EMIT refreshRequested();
            return true;
        case Qt::Key_F2:
            Q_EMIT renameRequested();
            return true;
        case Qt::Key_Delete:
            Q_EMIT removeRequested();
            return true;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}
