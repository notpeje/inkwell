#pragma once

// Surveillance des fichiers ouverts sur le disque (QFileSystemWatcher).
//
// Pour chaque fichier, une empreinte du contenu connu (lu ou écrit par Inkwell) sert de
// référence : un événement qui laisse le contenu identique est ignoré. C'est ainsi que nos
// propres enregistrements ne déclenchent rien : après un enregistrement, watch() relit le
// fichier et en refait la référence.
//
// QSaveFile (et la plupart des éditeurs) remplacent le fichier par renommage : l'inode
// change et QFileSystemWatcher cesse de le suivre. Le dossier parent est donc surveillé lui
// aussi : à chaque événement, le fichier est réarmé s'il existe encore (ou de nouveau).
//
// Les événements sont regroupés (délai court) : une écriture en plusieurs fois, ou une
// suppression suivie d'une recréation, ne donne qu'une vérification.

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

class QFileSystemWatcher;
class QTimer;

class FileWatcher : public QObject
{
    Q_OBJECT

public:
    explicit FileWatcher(QObject *parent = nullptr);

    // Commence à surveiller path, ou en refait la référence (contenu actuel du disque).
    // À appeler après chaque chargement ou enregistrement du fichier.
    void watch(const QString &path);
    void unwatch(const QString &path);
    bool isWatching(const QString &path) const { return m_entries.contains(path); }
    QStringList watchedFiles() const { return m_entries.keys(); }

    // Empreinte de la référence de path (vide : inconnu, absent ou illisible).
    QByteArray reference(const QString &path) const { return m_entries.value(path).fingerprint; }

    // Délai de regroupement des événements, en millisecondes (100 par défaut).
    void setDelay(int ms);

    // Empreinte d'un contenu, comparable à celle d'un fichier relu.
    static QByteArray fingerprint(const QByteArray &data);

Q_SIGNALS:
    // Contenu différent de la référence ; la référence devient ce nouveau contenu.
    void fileChanged(const QString &path);
    // Fichier disparu du disque (supprimé, renommé).
    void fileRemoved(const QString &path);
    // Fichier réapparu avec le contenu de la référence.
    void fileRestored(const QString &path);

private:
    struct Entry {
        QByteArray fingerprint;   // vide : illisible ou absent
        bool exists = false;
    };

    void ensureWatcher();
    void schedule(const QString &path);
    void scheduleDir(const QString &dir);
    void checkPending();
    void check(const QString &path);
    // Réarme le fichier dans QFileSystemWatcher s'il existe et n'y est plus.
    void rearm(const QString &path);
    static bool readFingerprint(const QString &path, QByteArray *out);
    static QString dirOf(const QString &path);

    QFileSystemWatcher *m_watcher = nullptr;   // enfant Qt, créé au premier watch()
    QTimer *m_timer;
    QHash<QString, Entry> m_entries;
    QHash<QString, int> m_dirs;   // dossier surveillé → nombre de fichiers suivis dedans
    QSet<QString> m_pending;
};
