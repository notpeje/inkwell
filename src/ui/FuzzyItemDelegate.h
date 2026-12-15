#pragma once

// Dessin d'une ligne de la recherche floue : le texte principal (nom du fichier, titre de
// la commande) avec les lettres trouvées en gras et en couleur, le raccourci à droite,
// et à la suite du nom, plus petit et estompé, le détail (chemin, identifiant de commande).
// Les morceaux sont lus dans les rôles de l'élément (voir Role).

#include "ui/PaintedItemDelegate.h"

class FuzzyItemDelegate : public PaintedItemDelegate
{
    Q_OBJECT

public:
    enum Role {
        DetailRole = Qt::UserRole + 1,   // QString : à la suite du texte ; peut être vide
        ShortcutRole,                    // QString : raccourci, à droite
        TextMatchesRole,                 // QList<int> : positions trouvées dans le texte
        DetailMatchesRole,               // QList<int> : positions trouvées dans le détail
        ItemRole,                        // int : indice de l'élément dans la liste complète
    };

    explicit FuzzyItemDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};
