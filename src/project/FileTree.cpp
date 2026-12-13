#include "project/FileTree.h"

#include "project/FileIconProvider.h"

#include <QFileSystemModel>
#include <QHeaderView>

FileTree::FileTree(QWidget *parent)
    : QTreeView(parent)
    , m_icons(std::make_unique<FileIconProvider>())
    , m_model(std::make_unique<QFileSystemModel>())
{
    m_model->setIconProvider(m_icons.get());
    // Le modèle ne lit rien tant qu'aucune racine n'est posée.
    m_model->setReadOnly(true);
    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);

    setModel(m_model.get());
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

    connect(this, &QTreeView::activated, this, &FileTree::onActivated);
}

FileTree::~FileTree() = default;

void FileTree::setRootPath(const QString &path)
{
    setRootIndex(m_model->setRootPath(path));
}

QString FileTree::rootPath() const
{
    return m_model->rootPath();
}

void FileTree::onActivated(const QModelIndex &index)
{
    if (!index.isValid() || m_model->isDir(index))
        return;
    Q_EMIT fileActivated(m_model->filePath(index));
}
