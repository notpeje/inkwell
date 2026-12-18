#pragma once

// Cahier en un seul fichier : archive tar du dossier, chiffrée par gpg (symétrique, AES-256).
// Lisible sans Inkwell : gpg -d cahier.tar.gpg | tar -x -C <dossier>
//
// La phrase de passe passe par l'entrée standard de gpg : jamais en argument ni dans
// l'environnement, jamais gardée par gpg-agent (--no-symkey-cache). Le tar en clair ne vit
// qu'un instant, sur le disque du cahier (qu'on suppose chiffré, LUKS) : à l'export dans
// workDir, jamais à côté du fichier exporté, souvent sur une clé USB.

#include <QDateTime>
#include <QString>

class QWidget;

namespace NotebookArchive {

enum class Failure { None, Canceled, BadPassphrase, Other };

// gpg trouvé dans le PATH ?
bool isAvailable();
// Date de la note la plus récente de dir (fichiers visibles ; l'état d'Inkwell est caché).
QDateTime newestNote(const QString &dir);

// Où passe le tar en clair de l'export : l'état d'Inkwell (.inkwell), dans le cahier et exclu du tar.
QString workDir(const QString &dir);
// Premier lien symbolique ou fichier spécial de dir, hors de l'état d'Inkwell, en chemin
// relatif ; vide s'il n'y en a pas. Un tel cahier exporté ne pourrait pas être réimporté.
QString firstOddEntry(const QString &dir);
// Taille maximale du tar déchiffré à l'import : il faut la place du tar et celle des
// fichiers extraits, sur le disque du cahier, en gardant une marge. 0 : pas de place.
qint64 importLimit(const QString &dir);

// file n'est remplacé qu'une fois l'archive complète, et prend la date newest.
// L'état d'Inkwell (.inkwell : index, session, copies de secours) n'est pas exporté.
// Refusé si le cahier contient un lien ou un fichier spécial (voir firstOddEntry).
// parent : fenêtre de la jauge, ou nul.
bool write(const QString &dir, const QString &file, const QString &passphrase, const QDateTime &newest,
           QWidget *parent, QString *error);
// Déchiffre et extrait dans un nouveau dossier à côté de dir, pour prendre sa place ; vide
// en cas d'échec, avec failure (et error, sauf annulé) remplis. Le tar déchiffré ne dépasse
// pas limit octets (contre une bombe de compression) ; limit négatif : importLimit(dir).
QString extract(const QString &file, const QString &passphrase, const QString &dir, QWidget *parent,
                QString *error, Failure *failure = nullptr, qint64 limit = -1);

} // namespace NotebookArchive
