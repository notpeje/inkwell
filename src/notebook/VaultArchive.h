#pragma once

// Coffre en un seul fichier : une archive tar du dossier chiffré, notes toujours chiffrées.
// La date du fichier est celle de la note la plus récente.

#include <QDateTime>
#include <QString>

class QWidget;

namespace VaultArchive {

// file n'est remplacé qu'une fois l'archive complète. parent : fenêtre de la jauge, ou nul.
bool write(const QString &dir, const QString &file, const QDateTime &newest, QWidget *parent, QString *error);
// Extrait dans un nouveau dossier à côté de dir, pour prendre sa place ; vide si l'archive
// n'est pas un coffre.
QString extract(const QString &file, const QString &dir, QWidget *parent, QString *error);

} // namespace VaultArchive
