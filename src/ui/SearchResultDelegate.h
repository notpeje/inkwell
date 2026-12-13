#pragma once

// Dessin d'une ligne de résultat dans la page de résultats : numéro de ligne estompé,
// puis la ligne avec l'occurrence surlignée ; avec un remplacement, l'ancien texte
// barré sur fond rouge suivi du nouveau sur fond vert (comme l'aperçu de Pulsar).
// Les morceaux sont lus dans les rôles de l'élément (voir Role) ; le remplacement est
// demandé au moment du dessin (replacementProvider) : changer le texte de remplacement ne
// touche à aucun élément, seules les lignes visibles sont recalculées.

#include "editor/Theme.h"

#include "ui/PaintedItemDelegate.h"

#include <functional>

class SearchResultDelegate : public PaintedItemDelegate
{
    Q_OBJECT

public:
    enum Role {
        LineRole = Qt::UserRole + 1,   // int : numéro affiché (à partir de 1)
        BeforeRole,                    // texte avant l'occurrence (déjà raccourci)
        MatchRole,                     // l'occurrence
        AfterRole,                     // texte après
    };
    // Nouveau texte d'une ligne ; QVariant vide : pas d'aperçu.
    using ReplacementProvider = std::function<QVariant(const QModelIndex &)>;

    explicit SearchResultDelegate(QObject *parent = nullptr);

    void setTheme(const Theme &theme) { m_theme = theme; }
    void setFont(const QFont &font) { m_font = font; }
    void setReplacementProvider(ReplacementProvider provider) { m_replacement = std::move(provider); }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
    Theme m_theme = Theme::dark();
    QFont m_font;
    ReplacementProvider m_replacement;
};
