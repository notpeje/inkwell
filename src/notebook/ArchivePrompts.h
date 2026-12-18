#pragma once

// Questions de l'export chiffré du cahier : phrase de passe, nouvelle phrase de passe,
// confirmation. Des fonctions remplaçables, pour les tests.

#include <QString>

#include <functional>
#include <optional>

class QWidget;

struct ArchivePrompts
{
    static constexpr int MinPassphrase = 8;

    // Rien : annulé. error : ce qui n'allait pas la fois d'avant, ou vide.
    std::function<std::optional<QString>(const QString &text, const QString &error)> passphrase;
    // Demandée deux fois, MinPassphrase caractères au moins. Rien : annulé.
    std::function<std::optional<QString>(const QString &text)> newPassphrase;
    std::function<bool(const QString &question, const QString &action)> confirm;

    static ArchivePrompts dialogs(QWidget *window);
};
