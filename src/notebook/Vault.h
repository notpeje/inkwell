#pragma once

// Coffre chiffré : un dossier gocryptfs, reconnu à son gocryptfs.conf. Ouvert, ses notes
// apparaissent en clair dans le dossier d'exécution de l'utilisateur (/run/user/…, en mémoire
// et fermé aux autres comptes), jamais sur le disque.
//
// Les mots de passe ne passent que par l'entrée standard de gocryptfs : ni argument, ni
// fichier, ni journal.

#include <QDateTime>
#include <QString>

class Vault
{
public:
    enum class Status { Ok, WrongPassword, Failed };
    struct Result
    {
        Status status = Status::Ok;
        QString error;
        explicit operator bool() const { return status == Status::Ok; }
    };
    enum class State {
        Closed,
        Open,
        Dead,   // gocryptfs tué : encore monté, mais illisible
    };

    // dir : dossier chiffré, chemin réel.
    explicit Vault(const QString &dir);

    static bool isVault(const QString &dir);
    static bool isAvailable();   // gocryptfs installé
    // Dans un dossier vide. key : clé de secours, qui ouvre le coffre sans mot de passe.
    static Result create(const QString &dir, const QString &password, QString *key);
    // Clé recopiée à la main : espaces et tirets permis. Vide : pas une clé.
    static QString normalizedKey(const QString &text);
    // Note la plus récente sous dir, dossiers cachés exclus (invalide : aucune).
    static QDateTime newestNote(const QString &dir);

    QString dir() const { return m_dir; }
    QString runtimeDir() const { return m_runtimeDir; }   // verrous des fenêtres
    QString notesDir() const { return m_notesDir; }       // notes en clair, coffre ouvert
    State state() const;

    // idleMinutes : gocryptfs referme le coffre seul si plus personne ne s'en sert (filet après
    // un plantage) ; 0 : jamais.
    Result open(const QString &password, int idleMinutes);
    // lazy : détaché même si un autre programme s'en sert encore.
    Result close(bool *lazy = nullptr);
    Result changePassword(const QString &old, const QString &password);
    // Nouveau mot de passe grâce à la clé de secours, vérifiée avant : gocryptfs accepterait
    // une clé fausse et rendrait le coffre illisible.
    Result resetPassword(const QString &key, const QString &password);

private:
    Result mount(const QStringList &options, const QString &secret);
    bool checkKey(const QString &key, QString *error);
    Result setPassword(const QStringList &options, const QString &secret, const QString &password);

    QString m_dir;
    QString m_runtimeDir;
    QString m_notesDir;
};
