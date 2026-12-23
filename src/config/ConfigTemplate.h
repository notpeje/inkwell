#pragma once

// Texte de config.json à sa création : toutes les clés, valeurs par défaut et commentaires
// qui décrivent chaque option. Toute nouvelle option s'ajoute ici.

#include <QByteArray>

namespace ConfigTemplate {

// keymapHelp : lignes de commentaire placées avant la section « keymap »
// (KeymapManager::configHelp) ; vide : renvoi à la doc.
QByteArray full(const QByteArray &keymapHelp = {});
// Sections commentées, écrites dans un fichier neuf ou ajoutées à un ancien (ensureSection).
QByteArray servers();
QByteArray mail();

} // namespace ConfigTemplate
