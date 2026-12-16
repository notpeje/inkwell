#pragma once

// Réglages de l'éditeur lus dans la section « editor » de config.json.
// Les valeurs ci-dessous sont les défauts (fichier absent, clé absente ou invalide).

#include <QString>

struct EditorSettings
{
    QString fontFamily;              // vide : choix de CodeFont
    int fontSize = 10;               // en points, borné à [6, 72]
    int tabWidth = 4;                // borné à [1, 16]
    bool softTabs = true;            // tabulation = espaces
    bool showLineNumbers = true;
    bool highlightCurrentLine = true;
    bool matchBraces = true;
    bool folding = true;
    bool indentGuides = true;
    bool showWhitespace = false;
    bool wordWrap = false;
    bool autocomplete = true;        // liste de complétion pendant la frappe
    int autocompleteMinLength = 3;   // lettres tapées avant la liste, borné à [1, 10]
    bool lint = true;                // ruff (Python), shellcheck (Bash), s'ils sont installés
    bool restoreSession = true;      // onglets du projet rouverts au lancement

    bool operator==(const EditorSettings &) const = default;
};
