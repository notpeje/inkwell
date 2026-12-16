#pragma once

// Un problème signalé par un linter, en coordonnées du texte analysé.

#include <QString>

struct LintProblem
{
    enum class Severity { Error, Warning, Info };

    int line = 0;        // depuis 0
    int column = 0;      // en caractères, depuis 0
    int endLine = 0;
    int endColumn = 0;   // exclue
    Severity severity = Severity::Warning;
    QString code;        // « F401 », « SC2086 »
    QString message;
    bool operator==(const LintProblem &) const = default;
};
