#pragma once

// Placement du graphe Git : une colonne (voie) par ligne de développement, calculée sur
// la liste des commits dans l'ordre de git log --topo-order (enfants avant parents).
//
// Chaque voie attend un commit (son oid). Un commit prend la voie qui l'attend (la plus à
// gauche s'il y en a plusieurs : les autres la rejoignent), sinon une voie libre. Son
// premier parent reprend sa voie, sauf s'il est déjà attendu ailleurs (on y rejoint) ; les
// autres parents (fusion) rejoignent leur voie ou en ouvrent une. Les voies ne bougent
// jamais : une voie libérée est réutilisée par le prochain commit qui en a besoin.
// La couleur suit la voie depuis son ouverture.

#include "git/GitLog.h"

#include <QList>

class GitGraphLayout
{
public:
    struct Segment
    {
        enum Kind {
            Through,   // voie qui passe : colonne from, du haut au bas de la ligne
            In,        // du haut de la colonne from jusqu'au commit
            Out,       // du commit jusqu'au bas de la colonne to
        };
        Kind kind = Through;
        int from = 0;
        int to = 0;
        int color = 0;
        bool operator==(const Segment &) const = default;
    };

    struct Row
    {
        int column = 0;   // colonne du commit
        int color = 0;
        int width = 1;    // colonnes occupées sur la ligne (pour la largeur du dessin)
        QList<Segment> segments;
    };

    static QList<Row> compute(const QList<GitLog::Commit> &commits);
    // Colonnes du dessin le plus large.
    static int maxWidth(const QList<Row> &rows);
};
