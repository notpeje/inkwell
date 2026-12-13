#pragma once

// Panneau de gauche : arborescence du dossier de projet.

#include <QTreeView>

#include <memory>

class FileIconProvider;
class QFileSystemModel;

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

Q_SIGNALS:
    // Émis quand l'utilisateur active (double-clic, Entrée) un fichier.
    void fileActivated(const QString &path);

private:
    void onActivated(const QModelIndex &index);

    // Ordre voulu : le modèle (et son fil de collecte, qui appelle le fournisseur d'icônes)
    // est détruit avant le fournisseur. D'où des unique_ptr plutôt qu'un parent Qt.
    std::unique_ptr<FileIconProvider> m_icons;
    std::unique_ptr<QFileSystemModel> m_model;
};
