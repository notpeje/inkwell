#pragma once

// Réglages du mode cahier (section « notebook » de config.json).

#include <QString>

struct NotebookSettings
{
    QString path;                                // dossier, « ~ » accepté ; vide : demandé
    QString theme = QStringLiteral("chocolat");  // valeur d'AppColor

    bool operator==(const NotebookSettings &) const = default;
};
