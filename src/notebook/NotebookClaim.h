#pragma once

// Le cahier n'est ouvert que dans une fenêtre à la fois, et suit l'utilisateur : celle qui
// le veut le demande à celle qui le tient.
//
// Verrou : flock sur <cahier>/.inkwell/lock, rendu par le noyau si la fenêtre meurt. Le
// fichier contient le nom d'une socket locale (dossier d'exécution de l'utilisateur), par
// laquelle la demande arrive. Le tenant rend le cahier (le verrou se libère) ou refuse.
//
// Tenant figé : force() remplace le fichier du verrou. L'ancien garde un verrou sur un
// fichier effacé : isHeld() devient faux chez lui, et il ne doit plus rien écrire.

#include <QElapsedTimer>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>

class QLocalServer;
class QLocalSocket;
class QTimer;

class NotebookClaim : public QObject
{
    Q_OBJECT

public:
    enum class Refusal {
        Kept,       // le tenant refuse (dialogue ouvert, note en conflit)
        NoAnswer,   // le tenant ne répond pas
        Error,      // verrou impossible (droits, système de fichiers)
    };
    // Appelée chez le tenant quand une autre fenêtre demande le cahier : l'enregistrer, le
    // fermer, et renvoyer vrai ; faux pour le garder.
    using Yielder = std::function<bool()>;

    static constexpr int AnswerTimeout = 3000;   // ms
    static constexpr int RetryDelay = 50;

    explicit NotebookClaim(QObject *parent = nullptr);
    ~NotebookClaim() override;

    void setYielder(Yielder yielder) { m_yield = std::move(yielder); }

    // Demande le cahier ; vrai s'il est pris tout de suite. Sinon granted ou refused suit.
    bool acquire(const QString &stateDir);
    // Prend le cahier d'un tenant qui ne répond pas (après refused(NoAnswer)).
    bool force(const QString &stateDir);
    // Rend le cahier, ou abandonne la demande en cours.
    void release();

    bool isPending() const;
    // Verrou tenu, et toujours le bon (voir force).
    bool isHeld() const;

Q_SIGNALS:
    void granted();
    void refused(NotebookClaim::Refusal reason);

private:
    enum class Lock { Taken, Busy, Failed };
    Lock tryLock();
    void retry();
    void ask();
    void refuse(Refusal reason);
    void listen();
    void answer(QLocalSocket *socket);

    QString m_path;      // fichier du verrou
    int m_fd = -1;
    int m_request = 0;   // numéro de la dernière demande (acquire)
    Yielder m_yield;
    QTimer *m_retry;     // demande en cours
    QElapsedTimer m_since;
    std::unique_ptr<QLocalSocket> m_socket;
    std::unique_ptr<QLocalServer> m_server;
};
