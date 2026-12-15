#pragma once

// Panneau de gauche : arborescence du dossier de projet. Les noms sont colorés d'après
// l'état Git (GitStatusProxy, entre le modèle de fichiers et la vue).

#include <QTreeView>

#include <memory>

class FileIconProvider;
class FileTreeDelegate;
class GitRepository;
class GitStatusProxy;
class QFileSystemModel;
class Theme;
class QMenu;

class FileTree : public QTreeView
{
    Q_OBJECT

public:
    explicit FileTree(QWidget *parent = nullptr);
    ~FileTree() override;

    // Affiche le dossier donné comme racine du projet.
    void setRootPath(const QString &path);
    QString rootPath() const;
    QFileSystemModel *fileModel() const { return m_model.get(); }
    GitStatusProxy *gitStatus() const { return m_gitStatus.get(); }
    // Index de la vue (celui du proxy) pour un chemin absolu.
    QModelIndex indexOf(const QString &path) const;
    QString filePath(const QModelIndex &index) const;

    void setGitRepository(GitRepository *repository);
    void setTheme(const Theme &theme);
    // Fichier de l'onglet courant, mis en avant (vide : aucun).
    void setCurrentFile(const QString &path);

    // Menu du clic droit pour cet élément (invalide : la racine). « Rechercher dans le
    // dossier… » : le dossier lui-même, ou celui du fichier.
    std::unique_ptr<QMenu> contextMenuFor(const QModelIndex &index);

Q_SIGNALS:
    // Émis quand l'utilisateur active (double-clic, Entrée) un fichier. Un dossier, lui,
    // s'ouvre et se ferme d'un simple clic.
    void fileActivated(const QString &path);
    // « Rechercher dans le dossier… » du clic droit.
    void searchInFolderRequested(const QString &dir);

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;
    // Sélection arrondie sur toute la largeur, sous la ligne.
    void drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void selectionChanged(const QItemSelection &selected, const QItemSelection &deselected) override;

private:
    void onActivated(const QModelIndex &index);
    // Simple clic sur un dossier : l'ouvre ou le ferme.
    void onClicked(const QModelIndex &index);

    bool isDir(const QModelIndex &index) const;

    // Ordre voulu : le proxy, puis le modèle (et son fil de collecte, qui appelle le
    // fournisseur d'icônes), puis le fournisseur sont détruits dans cet ordre (inverse de
    // la déclaration). D'où des unique_ptr plutôt qu'un parent Qt.
    std::unique_ptr<FileIconProvider> m_icons;
    std::unique_ptr<QFileSystemModel> m_model;
    std::unique_ptr<GitStatusProxy> m_gitStatus;
    FileTreeDelegate *m_delegate;   // enfant Qt
};
