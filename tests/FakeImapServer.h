#pragma once

// Faux serveur IMAP local pour les tests : deux dossiers, quelques messages, et le journal
// des commandes reçues. Réglages pour les cas d'erreur : identification refusée, silence,
// fermeture à une commande donnée.

#include <QByteArray>
#include <QByteArrayList>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>

class FakeImapServer
{
public:
    struct Message {
        quint32 uid;
        QByteArray flags;
        QByteArray raw;
    };

    FakeImapServer()
    {
        messages = {
            {11, "\\Seen", "From: Anne <anne@example.org>\r\nTo: u@example.org\r\nSubject: Premier\r\n"
                           "Date: Mon, 14 Dec 2026 09:00:00 +0000\r\n\r\nBonjour du premier.\r\n"},
            {12, "", "From: =?utf-8?Q?Ren=C3=A9?= <rene@example.org>\r\nTo: u@example.org\r\n"
                     "Subject: =?utf-8?Q?R=C3=A9union?=\r\nDate: Tue, 15 Dec 2026 10:30:00 +0000\r\n"
                     "Content-Type: text/plain; charset=utf-8\r\n\r\nÀ demain (salle {3}).\r\n"},
        };
        m_server.listen(QHostAddress::LocalHost);
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this] {
            while (QTcpSocket *socket = m_server.nextPendingConnection()) {
                ++connections;
                m_last = socket;
                QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
                    const QByteArray data = socket->readAll();
                    received += data;
                    QByteArray &buffer = m_buffers[socket];
                    buffer += data;
                    for (qsizetype end; (end = buffer.indexOf('\n')) >= 0;) {
                        const QByteArray line = buffer.left(end).trimmed();
                        buffer.remove(0, end + 1);
                        onLine(socket, line);
                    }
                });
                if (!silent)
                    socket->write(greeting + "\r\n");
            }
        });
    }

    int port() const { return m_server.serverPort(); }
    // Ferme la connexion, comme un serveur après une longue inactivité.
    void dropClient()
    {
        if (m_last)
            m_last->disconnectFromHost();
    }
    // Commandes reçues, sans leur étiquette.
    QByteArrayList commands;
    QByteArray received;   // tous les octets reçus
    QList<Message> messages;
    QByteArray greeting = "* OK pret";
    QByteArray loginError;      // réponse NO à LOGIN si non vide
    QByteArray dropOn;          // ferme à la commande qui commence ainsi
    bool silent = false;
    int connections = 0;

private:
    static QByteArray headersOf(const QByteArray &raw) { return raw.left(raw.indexOf("\r\n\r\n") + 4); }

    void onLine(QTcpSocket *socket, const QByteArray &line)
    {
        if (m_waitingCredentials) {
            m_waitingCredentials = false;
            credentials = QByteArray::fromBase64(line);
            socket->write(m_authTag + " OK\r\n");
            return;
        }
        const qsizetype space = line.indexOf(' ');
        const QByteArray tag = line.left(space);
        const QByteArray command = line.mid(space + 1);
        commands << command;
        if (silent)
            return;
        if (!dropOn.isEmpty() && command.startsWith(dropOn)) {
            socket->disconnectFromHost();
            return;
        }
        QByteArray out;
        if (command.startsWith("AUTHENTICATE PLAIN")) {
            m_waitingCredentials = true;
            m_authTag = tag;
            socket->write("+ \r\n");
            return;
        }
        if (command.startsWith("LOGIN") && !loginError.isEmpty()) {
            socket->write(tag + " NO " + loginError + "\r\n");
            return;
        }
        if (command.startsWith("LIST")) {
            out += "* LIST (\\HasNoChildren) \"/\" INBOX\r\n"
                   "* LIST (\\Noselect) \"/\" \"Conteneur\"\r\n"
                   "* LIST (\\Sent) \"/\" \"Envoy&AOk-s\"\r\n";
        } else if (command.startsWith("EXAMINE")) {
            m_inbox = command.contains("INBOX");
            out += "* FLAGS (\\Seen)\r\n* " + QByteArray::number(m_inbox ? messages.size() : 0) + " EXISTS\r\n";
        } else if (command.startsWith("FETCH")) {
            const QByteArrayList range = command.split(' ').value(1).split(':');
            for (int n = range.value(0).toInt(); n <= range.value(1).toInt() && n <= messages.size(); ++n) {
                const Message &m = messages[n - 1];
                const QByteArray headers = headersOf(m.raw);
                out += "* " + QByteArray::number(n) + " FETCH (UID " + QByteArray::number(m.uid) + " FLAGS (" + m.flags
                       + ") BODY[HEADER.FIELDS (FROM SUBJECT DATE)]<0> {" + QByteArray::number(headers.size())
                       + "}\r\n" + headers + ")\r\n";
            }
        } else if (command.startsWith("UID FETCH")) {
            const quint32 uid = command.split(' ').value(2).toUInt();
            out += "* 1 FETCH (FLAGS (\\Seen))\r\n";   // sans rapport : à ignorer
            for (const Message &m : std::as_const(messages)) {
                if (m.uid == uid)
                    out += "* 2 FETCH (UID " + QByteArray::number(uid) + " BODY[]<0> {"
                           + QByteArray::number(m.raw.size()) + "}\r\n" + m.raw + ")\r\n";
            }
        }
        socket->write(out + tag + " OK fini\r\n");
    }

public:
    QByteArray credentials;   // reçus par AUTHENTICATE PLAIN

private:
    QTcpServer m_server;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QPointer<QTcpSocket> m_last;
    QByteArray m_authTag;
    bool m_waitingCredentials = false;
    bool m_inbox = true;
};
