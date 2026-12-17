#pragma once

// Questions du coffre : mot de passe, nouveau mot de passe, clé de secours. Des fonctions
// remplaçables, pour les tests.

#include <QString>

#include <functional>
#include <optional>

class QWidget;

struct VaultPrompts
{
    struct Unlock
    {
        QString password;
        bool forgotten = false;   // passer par la clé de secours
    };
    static constexpr int MinPassword = 8;

    // Rien : annulé. error : ce qui n'allait pas la fois d'avant, ou vide.
    std::function<std::optional<Unlock>(const QString &text, const QString &error)> password;
    std::function<std::optional<QString>(const QString &text)> newPassword;
    std::function<std::optional<QString>(const QString &error)> rescueKey;
    std::function<void(const QString &key)> showKey;
    std::function<bool(const QString &question, const QString &action)> confirm;

    static VaultPrompts dialogs(QWidget *window);
};
