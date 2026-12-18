#pragma once

// Réglages du mode cahier (section « notebook » de config.json).

#include <QString>

struct NotebookSettings
{
    QString path;                              // dossier, « ~ » accepté ; vide : demandé
    QString theme = QStringLiteral("cahier");  // identifiant de ThemeCatalog

    bool operator==(const NotebookSettings &) const = default;
};
