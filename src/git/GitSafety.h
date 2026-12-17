#pragma once

// Garde-fous pour lancer git dans un dépôt qui n'est pas forcément de confiance (archive
// téléchargée, dossier copié) : sa config (.git/config et ses inclusions) et ses hooks
// peuvent faire exécuter des commandes à git (core.fsmonitor, hooks, filtres clean /
// smudge / process). Toute commande git d'Inkwell est lancée par GitCommand, qui s'en sert.
//
// Restent à la charge de chaque appel : --no-ext-diff, --no-textconv et --submodule=short
// (sinon diff.submodule=diff lance git dans un sous-module, avec son diff.external) pour
// show / diff,
// --ignore-submodules=dirty pour status / diff et -q pour switch (sinon git relance
// status dans un sous-module modifié, avec les filtres de sa config à lui),
// --end-of-options avant un nom venu du dépôt ou de l'utilisateur.

#include <QByteArray>
#include <QList>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <optional>
#include <utility>

class GitSafety
{
public:
    using Setting = std::pair<QString, QString>;   // clé, valeur

    // Arguments qui listent les filtres, programmes de signature et hooks de la config
    // (lancés avant chaque commande).
    static QStringList configArguments();

    // Options fixes : moniteur de fichiers, hooks et descente dans les sous-modules coupés.
    static QStringList baseOptions();

    // Réglages qui neutralisent les filtres, les programmes de signature (gpg.program…,
    // remis à ceux de git) et les hooks déclarés (hook.<nom>.command) définis dans la config du dépôt (portées
    // « local » et « worktree »), d'après la sortie de
    // `git config -z --show-scope --get-regexp`. Ceux de l'utilisateur
    // (global, système : git-lfs…) sont gardés. Rien (nullopt) : un nom du dépôt n'est pas de
    // l'UTF-8 et ne peut pas être neutralisé ; git ne doit pas être lancé.
    static std::optional<QList<Setting>> filterSettings(const QByteArray &listing);

    // env sans accès réseau pour git (aucune commande d'Inkwell n'en a besoin), et settings ajoutés par GIT_CONFIG_COUNT / GIT_CONFIG_KEY_n / GIT_CONFIG_VALUE_n
    // (à la suite de ceux déjà présents) : contrairement à « -c clé=valeur », une clé
    // contenant « = » (filtre nommé « x=y ») n'y est pas coupée en deux.
    static QProcessEnvironment environment(QProcessEnvironment env, const QList<Setting> &settings);
};
