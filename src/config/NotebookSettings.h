#pragma once

// Réglages du mode cahier (section « notebook » de config.json).

#include <QString>

struct NotebookSettings
{
    QString path;                              // dossier, « ~ » accepté ; vide : demandé
    QString theme = QStringLiteral("cahier");  // identifiant de ThemeCatalog

    int lockAfterMinutes = 15;                 // coffre refermé après ce temps sans usage ; 0 : jamais
    bool keyring = false;                      // mot de passe du coffre gardé dans le trousseau

    bool operator==(const NotebookSettings &) const = default;
};
