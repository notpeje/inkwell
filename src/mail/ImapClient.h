#pragma once

// Client IMAP en lecture seule (QSslSocket), asynchrone, une commande à la fois.
//
// Rien ne change sur le serveur : les dossiers sont ouverts par EXAMINE (lecture seule) et
// les messages lus par BODY.PEEK (ils restent non lus). Seules commandes envoyées : LOGIN
// (ou AUTHENTICATE PLAIN), LIST, EXAMINE, FETCH, LOGOUT.
//
// Le mot de passe ne part qu'une fois la connexion chiffrée et le certificat vérifié, et ne
// figure dans aucun message. Sans chiffrement (« none ») : vers cette machine seulement.

#include "config/MailSettings.h"
#include "mail/MailTypes.h"

#include <QByteArray>
#include <QList>
#include <QObject>

class QSslSocket;
class QTimer;

class ImapClient : public QObject
{
    Q_OBJECT

public:
    static constexpr int MaxMessages = 100;                    // messages listés, les plus récents
    static constexpr int MaxFolders = 2000;
    static constexpr qsizetype MaxMessageSize = 2 * 1024 * 1024;   // le reste n'est pas lu
    static constexpr int DefaultTimeoutMs = 30000;

    explicit ImapClient(QObject *parent = nullptr);
    ~ImapClient() override;

    // Cette machine : « localhost » ou une adresse de boucle locale.
    static bool isLocalHost(const QString &host);

    // Se connecte, puis foldersListed(). Une connexion en place est fermée d'abord.
    void open(const MailSettings &settings);
    // Ferme la connexion et oublie les demandes en attente, sans signal.
    void close();

    // Messages les plus récents du dossier : messagesListed(). Reconnexion si le serveur
    // a fermé entre-temps ; une demande plus récente remplace celles en attente.
    void selectFolder(const QByteArray &rawName);
    // Message du dossier choisi : messageLoaded().
    void fetchMessage(quint32 uid);

    // Connexion vue de l'extérieur ; Connected : identifié auprès du serveur.
    enum class Link { Closed, Connecting, Connected };
    Link link() const { return m_link; }

    bool isBusy() const { return m_state != State::Closed && m_state != State::Ready; }
    QByteArray folder() const { return m_folder; }
    void setTimeout(int ms) { m_timeoutMs = ms; }

Q_SIGNALS:
    void foldersListed(const QList<MailFolder> &folders);
    // Du plus récent au plus ancien ; total : nombre de messages du dossier.
    void messagesListed(const QByteArray &rawFolder, const QList<MailHeader> &messages, int total);
    // truncated : message coupé à MaxMessageSize.
    void messageLoaded(quint32 uid, const QByteArray &raw, bool truncated);
    void failed(const QString &error);
    void linkChanged(ImapClient::Link link);

private:
    enum class State { Closed, Connecting, Greeting, Ready, Running };
    enum class Kind { Login, List, Examine, Headers, Message };
    struct Command {
        Kind kind;
        QByteArray folder = {};   // Examine, Headers, Message
        bool listAfter = false;   // Examine : lister les messages ensuite
        quint32 uid = 0;          // Message
    };

    void setState(State state);
    // Signale linkChanged si la connexion a changé d'état.
    void updateLink();
    void connectToServer();
    void dropSocket();
    void onConnected();
    void onSocketError();
    void onReadyRead();
    void onResponse(const QByteArray &response);
    void onUntagged(const QByteArray &response);
    void onTagged(const QByteArray &response);
    void finishCommand(const Command &command);
    void login();
    void enqueue(const Command &command);
    void runNext();
    void send(const Command &command, const QByteArray &line);
    // Ferme la connexion et signale l'erreur.
    void fail(const QString &error);
    // Texte du serveur, sur une ligne, sans le mot de passe s'il y figurait.
    QString serverText(const QByteArray &text) const;

    MailSettings m_settings;
    QSslSocket *m_socket = nullptr;   // enfant Qt, un par connexion
    QTimer *m_timer;
    int m_timeoutMs = DefaultTimeoutMs;
    State m_state = State::Closed;
    Link m_link = Link::Closed;
    QByteArray m_buffer;
    QList<Command> m_queue;
    Command m_current{Kind::Login};
    QByteArray m_tag;
    int m_tagNumber = 0;
    QByteArray m_continuation;   // envoyée quand le serveur répond « + »
    QByteArray m_folder;         // dossier choisi
    QByteArray m_examined;       // dossier ouvert sur la connexion en cours

    // Résultats de la commande en cours.
    QList<MailFolder> m_folders;
    QList<std::pair<quint32, MailHeader>> m_headers;   // numéro dans le dossier, en-tête
    int m_exists = 0;
    QByteArray m_body;
    bool m_hasBody = false;
};
