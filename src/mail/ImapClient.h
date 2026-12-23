#pragma once

// Connexion IMAP à une boîte (Qt Network) : dossiers, liste des messages, contenu, lu / non
// lu, corbeille, copie des messages envoyés. Une commande à la fois, les suivantes attendent.
//
// Toujours chiffrée, certificat vérifié ; « none » n'est accepté que vers cette machine.
// Lire un message ne le marque pas comme lu (BODY.PEEK) : c'est markSeen qui le fait.

#include "config/MailSettings.h"
#include "mail/ImapParser.h"
#include "mail/MimeMessage.h"

#include <QObject>
#include <QQueue>
#include <QSslConfiguration>

#include <functional>

class QSslSocket;
class QTimer;

struct MailFolder
{
    enum class Role { Other, Inbox, Sent, Trash, Drafts, Junk };

    QByteArray path;    // nom sur le serveur
    QString name;       // nom affiché
    Role role = Role::Other;
    bool selectable = true;
};

struct MailSummary
{
    quint32 uid = 0;
    MailAddress from, to;
    QString subject;
    QDateTime date;
    qint64 size = 0;
    bool seen = false;
    bool answered = false;
};

class ImapClient : public QObject
{
    Q_OBJECT

public:
    static constexpr qint64 MaxMessage = 40 * 1000 * 1000;

    explicit ImapClient(QObject *parent = nullptr);
    ~ImapClient() override;

    // Se connecte, s'identifie, puis liste les dossiers.
    void open(const MailSettings &settings);
    void close();
    bool isOpen() const { return m_state != State::Closed; }
    bool isReady() const { return m_state == State::Ready; }
    bool isBusy() const { return m_running || !m_queue.isEmpty(); }

    // Les limit derniers messages du dossier ; messagesListed.
    void list(const QByteArray &folder, int limit);
    // Contenu entier d'un message du dossier listé ; messageFetched.
    void fetch(quint32 uid);
    void markSeen(quint32 uid, bool seen);
    void markAnswered(quint32 uid);
    // Vers un autre dossier ; removed une fois fait.
    void move(quint32 uid, const QByteArray &folder);
    void append(const QByteArray &folder, const QByteArray &message);

    // Dossier listé en dernier.
    QByteArray folder() const { return m_folder; }
    // Autorités de confiance en plus de celles du système (tests).
    void setSslConfiguration(const QSslConfiguration &ssl) { m_ssl = ssl; }

Q_SIGNALS:
    void foldersListed(const QList<MailFolder> &folders);
    void messagesListed(const QByteArray &folder, const QList<MailSummary> &messages, int total);
    void messageFetched(quint32 uid, const QByteArray &raw);
    void removed(quint32 uid);
    // Connexion perdue ou refusée : le client est fermé.
    void failed(const QString &error);
    // Commande refusée, connexion gardée.
    void commandFailed(const QString &error);
    void stateChanged();

private:
    enum class State { Closed, Connecting, Greeting, Login, Ready };
    using Handler = std::function<void(bool ok, const QString &text)>;

    // Morceaux de la commande : un littéral suit chaque morceau sauf le dernier.
    struct Command
    {
        QList<QByteArray> pieces;
        Handler done;
    };

    // Ajoute un argument à la commande : guillemets, ou littéral s'il le faut.
    static void addString(QList<QByteArray> &pieces, const QByteArray &text);
    void run(const QByteArray &text, Handler done);
    void run(QList<QByteArray> pieces, Handler done);
    // Suite d'une commande qui vient de finir : avant celles qui attendent, qui pourraient
    // changer de dossier.
    void runNext(const QByteArray &text, Handler done);
    void sendNext();
    void sendPiece();
    void onReadyRead();
    void onResponse(const QByteArray &response);
    void onUntagged(const QList<ImapValue> &values);
    void onGreeting();
    void login();
    void listFolders();
    void fetchSummaries(const QByteArray &folder, int limit);
    void addSummary(const ImapValue &data);
    void fail(const QString &error);
    static MailFolder folderFrom(const QList<ImapValue> &values);

    QSslSocket *m_socket;   // enfants Qt
    QTimer *m_timeout;
    QSslConfiguration m_ssl;
    MailSettings m_settings;
    State m_state = State::Closed;
    QByteArray m_buffer;
    qsizetype m_scanned = 0;  // tampon déjà examiné, voir ImapParser::responseSize
    qsizetype m_needed = 0;   // taille en dessous de laquelle inutile de relire le tampon
    QQueue<Command> m_queue;
    bool m_running = false;
    qsizetype m_piece = 0;
    int m_tag = 0;
    qsizetype m_received = 0;   // octets reçus depuis le départ de la commande
    QByteArrayList m_capabilities;

    // Résultats de la commande en cours.
    QList<MailFolder> m_folders;
    QList<MailSummary> m_summaries;
    qsizetype m_summaryLimit = 0;   // messages acceptés ; 0 : aucune liste demandée
    QByteArray m_body;
    quint32 m_bodyUid = 0;
    int m_exists = 0;
    QByteArray m_folder;
};
