#include "project/FileTree.h"

#include "project/FileIconProvider.h"
#include "project/FileTreeDelegate.h"
#include "project/GitStatusProxy.h"
#include "ui/AppStyle.h"
#include "ui/ToolTip.h"

#include <QContextMenuEvent>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMenu>
#include <QPainter>

FileTree::FileTree(QWidget *parent)
    : QTreeView(parent)
    , m_icons(std::make_unique<FileIconProvider>())
    , m_model(std::make_unique<QFileSystemModel>())
    , m_gitStatus(std::make_unique<GitStatusProxy>())
    , m_delegate(new FileTreeDelegate(m_gitStatus.get(), this))
{
    m_model->setIconProvider(m_icons.get());
    // Le modèle ne lit rien tant qu'aucune racine n'est posée.
    m_model->setReadOnly(true);
    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);

    m_gitStatus->setSourceModel(m_model.get());
    setModel(m_gitStatus.get());
    setItemDelegate(m_delegate);
    setHeaderHidden(true);
    // Une seule colonne (le nom) : taille, type et date ne servent pas ici.
    for (int col = 1; col < m_model->columnCount(); ++col)
        hideColumn(col);
    setAnimated(false);              // plus léger en déport d'écran
    setUniformRowHeights(true);      // accélère le calcul de mise en page
    setSortingEnabled(true);
    sortByColumn(0, Qt::AscendingOrder);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setRootIsDecorated(true);
    AppStyle::setAiry(this);
    setFrameShape(QFrame::NoFrame);
    setIndentation(16);
    // Un dossier s'ouvre et se ferme d'un simple clic (voir onClicked) : le double-clic
    // n'a plus à le faire, sinon il le basculerait une fois de trop.
    setExpandsOnDoubleClick(false);

    connect(this, &QTreeView::activated, this, &FileTree::onActivated);
    connect(this, &QTreeView::clicked, this, &FileTree::onClicked);
}

FileTree::~FileTree() = default;

void FileTree::setHiddenFilesShown(bool shown)
{
    const QDir::Filters filter = QDir::AllEntries | QDir::NoDotAndDotDot;
    m_model->setFilter(shown ? filter | QDir::Hidden : filter);
}

void FileTree::setRootPath(const QString &path)
{
    setRootIndex(m_gitStatus->mapFromSource(m_model->setRootPath(path)));
    m_gitStatus->setRootPath(m_model->rootPath());
}

QModelIndex FileTree::indexOf(const QString &path) const
{
    return m_gitStatus->mapFromSource(m_model->index(path));
}

QString FileTree::filePath(const QModelIndex &index) const
{
    return m_model->filePath(m_gitStatus->mapToSource(index));
}

bool FileTree::isDir(const QModelIndex &index) const
{
    return m_model->isDir(m_gitStatus->mapToSource(index));
}

void FileTree::setGitRepository(GitRepository *repository)
{
    m_gitStatus->setRepository(repository);
}

void FileTree::setTheme(const Theme &theme)
{
    m_gitStatus->setTheme(theme);
}

void FileTree::setCurrentFile(const QString &path)
{
    if (path == m_delegate->currentFile())
        return;
    m_delegate->setCurrentFile(path);
    viewport()->update();
}

QString FileTree::rootPath() const
{
    return m_model->rootPath();
}

void FileTree::onActivated(const QModelIndex &index)
{
    if (!index.isValid() || isDir(index))
        return;
    Q_EMIT fileActivated(filePath(index));
}

void FileTree::onClicked(const QModelIndex &index)
{
    // Clic sur la flèche : QTreeView a déjà basculé et n'émet pas clicked.
    if (index.isValid() && isDir(index))
        setExpanded(index, !isExpanded(index));
}

std::unique_ptr<QMenu> FileTree::contextMenuFor(const QModelIndex &index)
{
    QString dir = rootPath();
    if (index.isValid())
        dir = isDir(index) ? filePath(index) : QFileInfo(filePath(index)).absolutePath();
    auto menu = std::make_unique<QMenu>();
    if (dir.isEmpty())
        return menu;
    if (m_onRight && index.isValid() && !isDir(index)) {
        const QString path = filePath(index);
        connect(menu->addAction(m_onRight(path) ? tr("Ouvrir à gauche") : tr("Ouvrir à droite")), &QAction::triggered, this,
                [this, path] { Q_EMIT openBesideRequested(path); });
        menu->addSeparator();
    }
    connect(menu->addAction(tr("Nouveau fichier…")), &QAction::triggered, this,
            [this, dir] { Q_EMIT newFileRequested(dir); });
    if (m_drawingsOffered)
        connect(menu->addAction(tr("Nouveau dessin…")), &QAction::triggered, this,
                [this, dir] { Q_EMIT newDrawingRequested(dir); });
    connect(menu->addAction(tr("Nouveau dossier…")), &QAction::triggered, this,
            [this, dir] { Q_EMIT newFolderRequested(dir); });
    if (index.isValid()) {
        const QString path = filePath(index);
        menu->addSeparator();
        connect(menu->addAction(tr("Renommer…")), &QAction::triggered, this,
                [this, path] { Q_EMIT renameRequested(path); });
        connect(menu->addAction(tr("Mettre à la corbeille")), &QAction::triggered, this,
                [this, path] { Q_EMIT trashRequested(path); });
    }
    menu->addSeparator();
    QAction *search = menu->addAction(tr("Rechercher dans le dossier…"));
    search->setToolTip(ToolTip::plain(dir));
    connect(search, &QAction::triggered, this, [this, dir] { Q_EMIT searchInFolderRequested(dir); });
    return menu;
}

void FileTree::drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    if (selectionModel()->isSelected(index)) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(AppStyle::blend(palette().color(QPalette::Base), palette().color(QPalette::Highlight), 0.7));
        const QRectF row(0, option.rect.top(), viewport()->width(), option.rect.height());
        painter->drawRoundedRect(row.adjusted(0, 1, 0, -1), 7, 7);
        painter->restore();
    }
    QTreeView::drawRow(painter, option, index);
}

void FileTree::selectionChanged(const QItemSelection &selected, const QItemSelection &deselected)
{
    QTreeView::selectionChanged(selected, deselected);
    viewport()->update();   // Qt ne redessine que le nom, pas toute la ligne
}

void FileTree::reveal(const QString &path)
{
    const QModelIndex index = indexOf(path);
    if (!index.isValid())
        return;
    setCurrentIndex(index);
    scrollTo(index);
}

void FileTree::keyPressEvent(QKeyEvent *event)
{
    const QModelIndex index = currentIndex();
    if (index.isValid() && event->modifiers() == Qt::NoModifier) {
        if (event->key() == Qt::Key_F2) {
            Q_EMIT renameRequested(filePath(index));
            return;
        }
        if (event->key() == Qt::Key_Delete) {
            Q_EMIT trashRequested(filePath(index));
            return;
        }
    }
    QTreeView::keyPressEvent(event);
}

void FileTree::contextMenuEvent(QContextMenuEvent *event)
{
    const std::unique_ptr<QMenu> menu = contextMenuFor(indexAt(event->pos()));   // pos : coordonnées du viewport
    if (!menu->isEmpty())
        menu->exec(event->globalPos());
}
