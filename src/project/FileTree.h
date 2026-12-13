#pragma once

// Panneau de gauche : arborescence du dossier de projet.

#include <QTreeView>

#include <memory>

class FileIconProvider;
class QFileSystemModel;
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

private:
    void onActivated(const QModelIndex &index);
    // Simple clic sur un dossier : l'ouvre ou le ferme.
    void onClicked(const QModelIndex &index);

    // Ordre voulu : le modèle (et son fil de collecte, qui appelle le fournisseur d'icônes)
    // est détruit avant le fournisseur. D'où des unique_ptr plutôt qu'un parent Qt.
    std::unique_ptr<FileIconProvider> m_icons;
    std::unique_ptr<QFileSystemModel> m_model;
};
