#include "project/FileTree.h"

#include "project/FileIconProvider.h"
#include "project/GitStatusProxy.h"
#include "ui/ToolTip.h"

#include <QContextMenuEvent>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHeaderView>
#include <QMenu>

FileTree::FileTree(QWidget *parent)
    : QTreeView(parent)
    , m_icons(std::make_unique<FileIconProvider>())
    , m_model(std::make_unique<QFileSystemModel>())
    , m_gitStatus(std::make_unique<GitStatusProxy>())
{
    m_model->setIconProvider(m_icons.get());
    // Le modèle ne lit rien tant qu'aucune racine n'est posée.
    m_model->setReadOnly(true);
    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);

    m_gitStatus->setSourceModel(m_model.get());
    setModel(m_gitStatus.get());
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
    // Un dossier s'ouvre et se ferme d'un simple clic (voir onClicked) : le double-clic
    // n'a plus à le faire, sinon il le basculerait une fois de trop.
    setExpandsOnDoubleClick(false);

    connect(this, &QTreeView::activated, this, &FileTree::onActivated);
    connect(this, &QTreeView::clicked, this, &FileTree::onClicked);
}

FileTree::~FileTree() = default;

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
    QAction *search = menu->addAction(tr("Rechercher dans le dossier…"));
    search->setToolTip(ToolTip::plain(dir));
    connect(search, &QAction::triggered, this, [this, dir] { Q_EMIT searchInFolderRequested(dir); });
    return menu;
}

void FileTree::contextMenuEvent(QContextMenuEvent *event)
{
    const std::unique_ptr<QMenu> menu = contextMenuFor(indexAt(event->pos()));   // pos : coordonnées du viewport
    if (!menu->isEmpty())
        menu->exec(event->globalPos());
}
