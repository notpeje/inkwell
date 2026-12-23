#pragma once

// Faux serveurs de mail pour les tests, en clair sur cette machine : IMAP (assez pour
// ImapClient) et SMTP (note les messages reçus).

#include <QHash>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QTcpServer>
#include <QTcpSocket>

class FakeImapServer : public QTcpServer
{
public:
    struct Mail
    {
        int uid;
        QByteArray raw;
        QByteArrayList flags;
    };

    FakeImapServer()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            socket = s;
            pending.clear();
            connect(s, &QTcpSocket::readyRead, this, [this, s] { read(s); });
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            s->write(greeting);
        });
    }

    QHash<QByteArray, QList<Mail>> folders{{"INBOX", {}}, {"Corbeille", {}}, {"Envoy&AOk-s", {}}};
    QByteArray listReply = "* LIST (\\HasNoChildren) \"/\" INBOX\r\n"
                           "* LIST (\\Noselect) \"/\" Racine\r\n"
                           "* LIST (\\HasNoChildren \\Trash) \"/\" \"Corbeille\"\r\n"
                           "* LIST (\\HasNoChildren) \"/\" \"Envoy&AOk-s\"\r\n";
    QByteArray extraFetch;   // ajouté à la liste des messages
    QByteArray capabilities = "IMAP4rev1 UIDPLUS MOVE";
    QByteArray greeting = "* OK pret\r\n";
    QByteArray login;   // argument reçu
    QByteArrayList commands;
    bool refuseLogin = false;
    QSslConfiguration tls;       // certificat et clé
    bool implicitTls = false;    // chiffré dès la connexion
    QTcpSocket *socket = nullptr;

protected:
    void incomingConnection(qintptr handle) override
    {
        auto *s = new QSslSocket(this);
        s->setSocketDescriptor(handle);
        s->setSslConfiguration(tls);
        if (implicitTls)
            s->startServerEncryption();
        addPendingConnection(s);
    }

private:
    void read(QTcpSocket *s)
    {
        pending += s->readAll();
        while (true) {
            const qsizetype eol = pending.indexOf("\r\n", from);
            if (eol < 0)
                return;
            // Littéral annoncé : demande la suite.
            if (pending[eol - 1] == '}') {
                const qsizetype open = pending.lastIndexOf('{', eol);
                const qsizetype size = pending.mid(open + 1, eol - open - 2).toInt();
                if (asked != eol) {
                    asked = eol;
                    s->write("+ vas-y\r\n");
                }
                if (pending.size() < eol + 2 + size)
                    return;
                from = eol + 2 + size;
                continue;
            }
            const QByteArray line = pending.first(eol);
            pending.remove(0, eol + 2);
            from = 0;
            asked = -1;
            handle(s, line);
        }
    }
    void handle(QTcpSocket *s, const QByteArray &line)
    {
        const qsizetype space = line.indexOf(' ');
        const QByteArray tag = line.first(space);
        const QByteArray command = line.mid(space + 1);
        commands << command;
        QList<Mail> &mails = folders[selected];
        const auto find = [&](int uid) {
            for (Mail &m : mails)
                if (m.uid == uid)
                    return &m;
            return static_cast<Mail *>(nullptr);
        };
        const QByteArrayList words = command.split(' ');
        QByteArray result = "OK fait";
        if (command.startsWith("LOGIN ")) {
            login = command.mid(6);
            if (refuseLogin)
                result = "NO [AUTHENTICATIONFAILED] mauvais";
        } else if (command == "CAPABILITY") {
            s->write("* CAPABILITY " + capabilities + "\r\n");
        } else if (command.startsWith("LIST")) {
            s->write(listReply);
        } else if (command.startsWith("SELECT ")) {
            selected = command.mid(7).replace("\"", "");
            s->write("* " + QByteArray::number(folders[selected].size()) + " EXISTS\r\n* 0 RECENT\r\n");
        } else if (command.startsWith("FETCH ")) {
            s->write(extraFetch);
            const QByteArrayList range = words.at(1).split(':');
            for (int i = range.at(0).toInt(); i <= range.at(1).toInt(); ++i) {
                const Mail &m = mails.at(i - 1);
                const QByteArray headers = m.raw.first(m.raw.indexOf("\r\n\r\n") + 4);
                s->write("* " + QByteArray::number(i) + " FETCH (UID " + QByteArray::number(m.uid) + " FLAGS ("
                         + m.flags.join(' ') + ") INTERNALDATE \"17-Jul-2026 02:44:25 -0700\" RFC822.SIZE "
                         + QByteArray::number(m.raw.size()) + " BODY[HEADER.FIELDS (FROM TO SUBJECT DATE)] {"
                         + QByteArray::number(headers.size()) + "}\r\n" + headers + ")\r\n");
            }
        } else if (command.startsWith("UID FETCH ")) {
            if (const Mail *m = find(words.at(2).toInt()))
                s->write("* 1 FETCH (UID " + words.at(2) + " BODY[] {" + QByteArray::number(m->raw.size()) + "}\r\n" + m->raw + ")\r\n");
        } else if (command.startsWith("UID STORE ")) {
            if (Mail *m = find(words.at(2).toInt())) {
                const QByteArray flag = QByteArray(words.at(4)).replace("(", "").replace(")", "");
                m->flags.removeAll(flag);
                if (words.at(3).startsWith('+'))
                    m->flags << flag;
            }
        } else if (command.startsWith("UID MOVE ") || command.startsWith("UID COPY ")) {
            const QByteArray target = QByteArray(words.at(3)).replace("\"", "");
            if (const Mail *m = find(words.at(2).toInt())) {
                const Mail copy = *m;
                folders[target] << copy;
                if (words.at(1) == "MOVE")
                    folders[selected].removeIf([&](const Mail &x) { return x.uid == copy.uid; });
            }
        } else if (command.startsWith("APPEND ")) {
            const QByteArray target = words.at(1).mid(1, words.at(1).size() - 2);
            folders[target] << Mail{99, command.mid(command.indexOf("}\r\n") + 3), {"\\Seen"}};
        }
        s->write(tag + ' ' + result + "\r\n");
        if (command == "STARTTLS") {
            s->write("* CAPABILITY PIEGE\r\n");   // injecté en clair : ne doit pas compter
            s->flush();
            static_cast<QSslSocket *>(s)->startServerEncryption();
        }
    }

    QByteArray pending, selected;
    qsizetype from = 0;
    qsizetype asked = -1;
};

class FakeSmtpServer : public QTcpServer
{
public:
    FakeSmtpServer()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            s->write("220 pret\r\n");
            connect(s, &QTcpSocket::readyRead, this, [this, s] {
                while (s->canReadLine()) {
                    const QByteArray line = s->readLine();
                    if (inData) {
                        if (line == ".\r\n") {
                            inData = false;
                            s->write(refuse ? "554 refuse\r\n" : "250 recu\r\n");
                        } else {
                            message += line;
                        }
                        continue;
                    }
                    if (line.startsWith("RCPT TO:"))
                        recipients << line.mid(8).trimmed();
                    if (line.startsWith("MAIL FROM:"))
                        sender = line.mid(10).trimmed();
                    inData = line.startsWith("DATA");
                    s->write(inData ? "354 vas-y\r\n" : "250 ok\r\n");
                }
            });
        });
    }

    QByteArray message, sender;
    QByteArrayList recipients;
    bool refuse = false;

private:
    bool inData = false;
};
