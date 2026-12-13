#pragma once

// Garde-fous pour lancer git dans un dépôt qui n'est pas forcément de confiance (archive
// téléchargée, dossier copié) : sa config (.git/config et ses inclusions) et ses hooks
// peuvent faire exécuter des commandes à git (core.fsmonitor, hooks, filtres clean /
// smudge / process). Toute commande git d'Inkwell commence par options().
//
// Restent à la charge de chaque appel : --no-ext-diff et --no-textconv pour show / diff,
// --end-of-options avant un nom venu du dépôt ou de l'utilisateur.

#include <QByteArray>
#include <QString>
#include <QStringList>

class GitSafety
{
public:
    // Options à placer avant la sous-commande : options fixes, plus les filtres définis
    // par le dépôt ouvert dans dir neutralisés (config lue à chaque appel, ~2 ms).
    static QStringList options(const QString &dir);

    // Options fixes : moniteur de fichiers et hooks coupés.
    static QStringList baseOptions();

    // Options qui neutralisent les filtres définis dans la config du dépôt (portées
    // « local » et « worktree »), d'après la sortie de
    // `git config -z --show-scope --get-regexp ^filter\.`. Ceux de l'utilisateur
    // (global, système : git-lfs…) sont gardés.
    static QStringList filterOptions(const QByteArray &listing);
};
