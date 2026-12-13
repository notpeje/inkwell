#pragma once

// Garde-fous pour lancer git dans un dépôt qui n'est pas forcément de confiance (archive
// téléchargée, dossier copié) : sa config (.git/config et ses inclusions) et ses hooks
// peuvent faire exécuter des commandes à git (core.fsmonitor, hooks, filtres clean /
// smudge / process). Toute commande git d'Inkwell est lancée par start().
//
// Restent à la charge de chaque appel : --no-ext-diff et --no-textconv pour show / diff,
// --ignore-submodules=dirty pour status / diff et -q pour switch (sinon git relance
// status dans un sous-module modifié, avec les filtres de sa config à lui),
// --end-of-options avant un nom venu du dépôt ou de l'utilisateur.

#include <QByteArray>
#include <QList>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <utility>

class QProcess;

class GitSafety
{
public:
    using Setting = std::pair<QString, QString>;   // clé, valeur

    // Lance git (GitRepository::gitProgram) dans dir : options fixes devant args, filtres du
    // dépôt neutralisés par l'environnement (config lue à chaque appel, ~2 ms).
    static void start(QProcess *process, const QString &dir, const QStringList &args);

    // Options fixes : moniteur de fichiers, hooks et descente dans les sous-modules coupés.
    static QStringList baseOptions();

    // Réglages qui neutralisent les filtres définis dans la config du dépôt (portées
    // « local » et « worktree »), d'après la sortie de
    // `git config -z --show-scope --get-regexp ^filter\.`. Ceux de l'utilisateur
    // (global, système : git-lfs…) sont gardés.
    static QList<Setting> filterSettings(const QByteArray &listing);

    // env avec settings ajoutés par GIT_CONFIG_COUNT / GIT_CONFIG_KEY_n / GIT_CONFIG_VALUE_n
    // (à la suite de ceux déjà présents) : contrairement à « -c clé=valeur », une clé
    // contenant « = » (filtre nommé « x=y ») n'y est pas coupée en deux.
    static QProcessEnvironment environment(QProcessEnvironment env, const QList<Setting> &settings);
};
