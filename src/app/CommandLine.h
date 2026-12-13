#pragma once

// Interprétation des chemins passés à « iw » sur la ligne de commande.

#include <QString>
#include <QStringList>

struct OpenRequest {
    QString projectDir;   // vide : pas de projet
    QStringList files;    // chemins absolus des fichiers à ouvrir
};

// Un dossier devient le projet (le premier seulement) ; les autres arguments sont
// des fichiers, existants ou non. Sans dossier, le parent du premier fichier
// devient le projet.
OpenRequest parseOpenRequest(const QStringList &args);
