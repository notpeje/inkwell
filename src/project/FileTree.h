#pragma once

// Panneau de gauche : arborescence du dossier de projet. Les noms sont colorés d'après
// l'état Git (GitStatusProxy, entre le modèle de fichiers et la vue).

#include <QTreeView>

#include <functional>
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
    // Fichiers cachés (« .nom ») montrés, par défaut ; faux pour le cahier.
    void setHiddenFilesShown(bool shown);
    // « Nouveau dessin… » au clic droit (cahier).
    void setDrawingsOffered(bool offered) { m_drawingsOffered = offered; }
    // « Ouvrir à droite » au clic droit sur un fichier (code) ; « à gauche » si onRight dit
    // qu'il est déjà à droite.
    void setBesideOffered(std::function<bool(const QString &)> onRight) { m_onRight = std::move(onRight); }
    // Sélectionne un élément et le montre (dossiers parents ouverts).
    void reveal(const QString &path);
    // Fichier de l'onglet courant, mis en avant (vide : aucun).
    void setCurrentFile(const QString &path);

    // Menu du clic droit pour cet élément (invalide : la racine). « Rechercher dans le
    // dossier… », « Nouveau fichier… » : le dossier lui-même, ou celui du fichier. Renommer et
    // corbeille : l'élément (f2 et suppr au clavier). L'arbre n'agit pas : il émet des demandes.
    std::unique_ptr<QMenu> contextMenuFor(const QModelIndex &index);

Q_SIGNALS:
    // Émis quand l'utilisateur active (double-clic, Entrée) un fichier. Un dossier, lui,
    // s'ouvre et se ferme d'un simple clic.
    void fileActivated(const QString &path);
    // « Ouvrir à droite » ou « Ouvrir à gauche ».
    void openBesideRequested(const QString &path);
    // « Rechercher dans le dossier… » du clic droit.
    void searchInFolderRequested(const QString &dir);
    void newFileRequested(const QString &dir);
    void newDrawingRequested(const QString &dir);
    void newFolderRequested(const QString &dir);
    void renameRequested(const QString &path);
    void trashRequested(const QString &path);

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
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
    bool m_drawingsOffered = false;
    std::function<bool(const QString &)> m_onRight;   // vide : une seule colonne
};
