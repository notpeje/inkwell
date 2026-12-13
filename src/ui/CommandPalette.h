#pragma once

// ctrl-shift-p : palette de commandes, comme command-palette de Pulsar. Toutes les commandes
// actives du registre, par titre (ordre alphabétique quand le motif est vide), avec leur
// identifiant dessous et leur raccourci à droite ; le motif est cherché dans les deux.
// Choisir une commande la lance, après avoir rendu le focus à l'éditeur.

#include "ui/FuzzyPopup.h"

#include <QStringList>

class CommandRegistry;
class KeymapManager;

class CommandPalette : public FuzzyPopup
{
    Q_OBJECT

public:
    static constexpr const char *ToggleId = "command-palette:toggle";

    CommandPalette(CommandRegistry *registry, KeymapManager *keymap, QWidget *window);

    // Ouvre la palette (liste relue : raccourcis et commandes actives à jour), ou la ferme.
    void toggle();
    // Titre d'une action sans « & » ni « … » final.
    static QString cleanTitle(const QString &title);

protected:
    void accept(int item) override;

private:
    void reload();

    CommandRegistry *m_registry;   // non propriétaires
    KeymapManager *m_keymap;
    QStringList m_ids;             // identifiant de chaque élément
};
