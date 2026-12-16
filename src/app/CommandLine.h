#pragma once

// Interprétation des chemins passés à « ik » sur la ligne de commande.

#include <QHash>
#include <QString>
#include <QStringList>

#include <utility>

struct OpenRequest {
    QString projectDir;   // vide : pas de projet
    QStringList files;    // chemins absolus des fichiers à ouvrir
    // « fichier:42 » ou « fichier:42:7 » : ligne et colonne, depuis 1.
    QHash<QString, std::pair<int, int>> positions;
};

// Un dossier devient le projet (le premier seulement) ; les autres arguments sont
// des fichiers, existants ou non. « fichier:42 » ouvre à la ligne 42, sauf si un fichier
// porte exactement ce nom. Sans dossier, le parent du premier fichier
// devient le projet. Sans aucun argument, currentDir (le répertoire courant) devient
// le projet, sauf s'il est vide, le dossier personnel ou la racine : c'est le cas d'un
// lancement depuis le menu du bureau, où ouvrir ~ comme projet n'aurait pas de sens.
OpenRequest parseOpenRequest(const QStringList &args, const QString &currentDir = QString());
