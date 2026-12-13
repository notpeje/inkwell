#pragma once

// Résultats d'une recherche, tels que la page de résultats les affiche : une liste
// d'occurrences par fichier. Produits par FileSearch (fichiers d'un dossier) ou par
// SearchController (fichier de l'éditeur courant).

#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

struct SearchHit
{
    int line = 0;              // ligne, à partir de 0
    qsizetype column = 0;      // début dans la ligne (unités UTF-16)
    qsizetype length = 0;      // longueur, coupée à la fin de la ligne
    QString lineText;          // la ligne, sans sa fin de ligne
    QStringList captures;      // [0] le texte trouvé, puis les groupes (remplacement $1…)
    long position = -1;        // octets dans l'éditeur (fichier courant) ; -1 : fichier sur disque
    long endPosition = -1;
};

struct FileHits
{
    QString path;              // absolu ; vide : éditeur sans titre
    QString displayName;       // relatif à la racine de la recherche
    QList<SearchHit> hits;
};

Q_DECLARE_METATYPE(FileHits)
