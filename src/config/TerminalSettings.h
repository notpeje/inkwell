#pragma once

// Réglages du terminal intégré lus dans la section « terminal » de config.json.
// Les valeurs ci-dessous sont les défauts (fichier absent, clé absente ou invalide).

#include <QString>

struct TerminalSettings
{
    QString shell;         // vide : $SHELL, sinon /bin/bash
    QString fontFamily;    // vide : police de l'éditeur
    int fontSize = 0;      // en points, 0 (taille de l'éditeur) ou de 6 à 72
    QString colorScheme;   // vide : suit le thème (DarkPastels / BlackOnWhite)

    bool operator==(const TerminalSettings &) const = default;
};
