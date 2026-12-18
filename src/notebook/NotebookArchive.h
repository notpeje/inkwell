#pragma once

// Cahier en un seul fichier : archive tar du dossier, chiffrée par gpg (symétrique, AES-256).
// Lisible sans Inkwell : gpg -d cahier.tar.gpg | tar -x -C <dossier>
//
// La phrase de passe passe par l'entrée standard de gpg : jamais en argument ni dans
// l'environnement, jamais gardée par gpg-agent (--no-symkey-cache). Le tar en clair ne vit
// qu'un instant, à côté du fichier, sur un disque qu'on suppose chiffré (LUKS).

#include <QDateTime>
#include <QString>

class QWidget;

namespace NotebookArchive {

enum class Failure { None, Canceled, BadPassphrase, Other };

// gpg trouvé dans le PATH ?
bool isAvailable();
// Date de la note la plus récente de dir (fichiers visibles ; l'état d'Inkwell est caché).
QDateTime newestNote(const QString &dir);

// file n'est remplacé qu'une fois l'archive complète, et prend la date newest.
// L'état d'Inkwell (.inkwell : index, session, copies de secours) n'est pas exporté.
// parent : fenêtre de la jauge, ou nul.
bool write(const QString &dir, const QString &file, const QString &passphrase, const QDateTime &newest,
           QWidget *parent, QString *error);
// Déchiffre et extrait dans un nouveau dossier à côté de dir, pour prendre sa place ; vide
// en cas d'échec, avec failure (et error, sauf annulé) remplis.
QString extract(const QString &file, const QString &passphrase, const QString &dir, QWidget *parent,
                QString *error, Failure *failure = nullptr);

} // namespace NotebookArchive
