#pragma once

// Linters connus : quel programme pour quel texte, ses arguments, la lecture de sa sortie.
// Pur, rien n'est lancé ici (voir LintController).
//
// Le fichier ouvert peut venir de n'importe qui, sa configuration aussi :
// - programme cherché dans le PATH seulement, jamais dans le projet (.venv/bin/ruff) ;
// - ruff lit la configuration du projet (elle ne lance rien), sans cache ni correction ;
// - shellcheck l'ignore (--norc) : « external-sources=true » lui ferait lire les fichiers
//   cités par le script. Ses directives dans le script (# shellcheck disable=…) comptent.

#include "lint/LintProblem.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

class LintTool
{
public:
    enum class Id { Ruff, ShellCheck };

    // Linter d'un langage (LexerFactory) ; firstLine : zsh n'est pas géré par shellcheck.
    static std::optional<Id> forText(const QString &language, const QString &path, const QString &firstLine);
    static QString program(Id id);
    // Chemin absolu du programme ; vide s'il n'est pas installé.
    static QString executable(Id id);
    // Le texte est donné sur l'entrée standard. path vide : fichier sans titre.
    static QStringList arguments(Id id, const QString &path, const QString &firstLine);
    // Problèmes dans l'ordre du texte ; nullopt si la sortie n'est pas celle attendue.
    static std::optional<QList<LintProblem>> parse(Id id, const QByteArray &output);
};
