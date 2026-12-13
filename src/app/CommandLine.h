#pragma once

// Interprétation des chemins passés à « ik » sur la ligne de commande.

#include <QString>
#include <QStringList>

struct OpenRequest {
    QString projectDir;   // vide : pas de projet
    QStringList files;    // chemins absolus des fichiers à ouvrir
};

// Un dossier devient le projet (le premier seulement) ; les autres arguments sont
// des fichiers, existants ou non. Sans dossier, le parent du premier fichier
// devient le projet. Sans aucun argument, currentDir (le répertoire courant) devient
// le projet, sauf s'il est vide, le dossier personnel ou la racine : c'est le cas d'un
// lancement depuis le menu du bureau, où ouvrir ~ comme projet n'aurait pas de sens.
OpenRequest parseOpenRequest(const QStringList &args, const QString &currentDir = QString());
