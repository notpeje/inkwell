#pragma once

// Panneau de gauche : arborescence du dossier de projet.

#include <QTreeView>

class QFileSystemModel;

class FileTree : public QTreeView
{
    Q_OBJECT

public:
    explicit FileTree(QWidget *parent = nullptr);

    // Affiche le dossier donné comme racine du projet.
    void setRootPath(const QString &path);
    QString rootPath() const;

Q_SIGNALS:
    // Émis quand l'utilisateur active (double-clic, Entrée) un fichier.
    void fileActivated(const QString &path);

private:
    void onActivated(const QModelIndex &index);

    QFileSystemModel *m_model;   // enfant Qt de l'arbre
};
