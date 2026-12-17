#pragma once

// Mot de passe du coffre dans le trousseau de la session, par secret-tool (libsecret-tools).
// Utilisé seulement si « notebook.keyring » vaut true.

#include <QString>

namespace Keyring {

bool isAvailable();
QString load(const QString &id);   // vide : absent, ou trousseau fermé
bool store(const QString &id, const QString &password);
void clear(const QString &id);

} // namespace Keyring
