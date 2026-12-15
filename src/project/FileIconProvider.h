#pragma once

// Icônes de l'arborescence, dessinées à la volée (nettes à toute taille, aucun fichier
// d'icône ni thème du bureau) :
// dossier, image ou page, au trait et en gris ; de la couleur d'accent sur la ligne choisie.
// Elles suivent la palette de l'application au moment du dessin.
//
// QFileSystemModel appelle icon() depuis son fil de collecte : le cache est protégé.

#include <QAbstractFileIconProvider>
#include <QHash>
#include <QIcon>
#include <QMutex>

class FileIconProvider : public QAbstractFileIconProvider
{
public:
    FileIconProvider() = default;

    QIcon icon(IconType type) const override;
    QIcon icon(const QFileInfo &info) const override;

    // Clé de l'icône d'un fichier : « folder », « file » ou « image », d'après son nom.
    static QString iconKey(const QFileInfo &info);

private:
    QIcon iconFor(const QString &key) const;

    mutable QMutex m_mutex;
    mutable QHash<QString, QIcon> m_cache;
};
