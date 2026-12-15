#pragma once

// Dessin de la colonne description du graphe Git : les voies (lignes colorées et pastille
// du commit, lues dans GitLogModel::layoutRow), les badges des références (branches,
// branches distantes, étiquettes, HEAD), le sujet du commit, et la date courte
// à droite. Les autres colonnes (cachées dans la page) gardent le dessin standard.

#include "editor/Theme.h"

#include <QColor>
#include <QList>
#include "ui/PaintedItemDelegate.h"

class GitGraphDelegate : public PaintedItemDelegate
{
    Q_OBJECT

public:
    struct Badge
    {
        enum Kind { Head, Branch, Remote, Tag, Other };
        Kind kind = Other;
        QString text;
        bool head = false;   // branche courante (HEAD -> …)
        bool operator==(const Badge &) const = default;
    };

    // Largeur d'une voie, en pixels.
    static constexpr int LaneWidth = 14;
    static constexpr int MaxAlignedLanes = 12;

    explicit GitGraphDelegate(QObject *parent = nullptr);

    void setTheme(const Theme &theme);
    // Couleur d'une voie (cycle sur une palette tirée du thème).
    QColor laneColor(int color) const;

    // Références de git log --decorate=full en badges (origin/HEAD écarté).
    static QList<Badge> badges(const QStringList &refs);

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
    Theme m_theme = Theme::dark();
    QList<QColor> m_lanes;
};
