#pragma once

// Petit serveur FTP pour les tests, dans le même processus : sert un dossier, note les
// commandes reçues. Assez pour curl (EPSV, LIST, RETR, STOR, MKD, RNFR…).

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QLocale>
#include <QTcpServer>
#include <QTcpSocket>

class FakeFtpServer : public QTcpServer
{
public:
    explicit FakeFtpServer(const QString &root) : m_root(root)
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *socket = nextPendingConnection();
            auto *session = new Session(this, socket);
            session->reply("220 pret");
        });
    }

    QByteArrayList commands;
    QByteArray password = "s\"e\\c";
    bool endless = false; // RETR : envoie sans fin
    bool stall = false;   // RETR : ne répond plus

private:
    struct Session : QObject
    {
        Session(FakeFtpServer *s, QTcpSocket *c) : QObject(c), server(s), control(c)
        {
            connect(c, &QTcpSocket::readyRead, this, [this] {
                while (control->canReadLine())
                    handle(control->readLine().trimmed());
            });
            connect(c, &QTcpSocket::disconnected, c, &QObject::deleteLater);
        }
        void reply(const QByteArray &line) { control->write(line + "\r\n"); }
        QString real(const QString &path) const
        {
            return server->m_root + QDir::cleanPath(path.startsWith(QLatin1Char('/')) ? path : cwd + QLatin1Char('/') + path);
        }
        // Lance fn dès que la connexion de données est là.
        void withData(std::function<void(QTcpSocket *)> fn)
        {
            reply("150 ouvert");
            if (QTcpSocket *d = data->nextPendingConnection())
                fn(d);
            else
                connect(data, &QTcpServer::newConnection, this, [this, fn] { fn(data->nextPendingConnection()); });
        }
        void send(const QByteArray &bytes)
        {
            withData([this, bytes](QTcpSocket *d) {
                d->write(bytes);
                d->disconnectFromHost();
                reply("226 fini");
            });
        }
        void handle(const QByteArray &line)
        {
            server->commands << line;
            const QByteArray verb = line.left(line.indexOf(' ') < 0 ? line.size() : line.indexOf(' ')).toUpper();
            const QString arg = QString::fromUtf8(line.mid(verb.size() + 1));
            if (verb == "USER") {
                reply("331 mot de passe");
            } else if (verb == "PASS") {
                reply(arg.toUtf8() == server->password ? "230 ok" : "530 refuse");
            } else if (verb == "PWD") {
                reply("257 \"/\"");
            } else if (verb == "CWD") {
                const bool ok = QFileInfo(real(arg)).isDir();
                if (ok)
                    cwd = QDir::cleanPath(arg.startsWith(QLatin1Char('/')) ? arg : cwd + QLatin1Char('/') + arg);
                reply(ok ? "250 ok" : "550 absent");
            } else if (verb == "EPSV") {
                delete data;
                data = new QTcpServer(this);
                data->listen(QHostAddress::LocalHost);
                reply("229 ok (|||" + QByteArray::number(data->serverPort()) + "|)");
            } else if (verb == "LIST") {
                QByteArray out;
                const auto infos = QDir(real(cwd)).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
                for (const QFileInfo &info : infos)
                    out += (info.isSymLink() ? "l" : info.isDir() ? "d" : "-") + QByteArray("rw-r--r-- 1 moi moi ")
                           + QByteArray::number(info.size()) + " Dec 23 2026 " + info.fileName().toUtf8()
                           + (info.isSymLink() ? QByteArray(" -> x") : QByteArray()) + "\r\n";
                send(out + extra());
            } else if (verb == "SIZE" || verb == "MDTM") {
                reply("502 non");
            } else if (verb == "RETR") {
                QFile f(real(arg));
                if (!f.open(QIODevice::ReadOnly))
                    reply("550 absent");
                else if (server->endless)
                    withData([](QTcpSocket *d) {
                        const auto more = [d] {
                            if (d->bytesToWrite() < 4000000)
                                d->write(QByteArray(1000000, 'x'));
                        };
                        connect(d, &QTcpSocket::bytesWritten, d, more);
                        more();
                    });
                else if (server->stall)
                    withData([](QTcpSocket *) {});
                else
                    send(f.readAll());
            } else if (verb == "STOR") {
                const QString path = real(arg);
                withData([this, path](QTcpSocket *d) {
                    const auto finish = [this, path, d] {
                        QFile f(path);
                        const bool ok = f.open(QIODevice::WriteOnly);
                        f.write(d->readAll());
                        reply(ok ? "226 fini" : "553 refuse");
                    };
                    if (d->state() == QAbstractSocket::UnconnectedState)
                        finish();
                    else
                        connect(d, &QTcpSocket::disconnected, this, finish);
                });
            } else if (verb == "MKD") {
                reply(QDir().mkdir(real(arg)) ? "257 cree" : "550 refuse");
            } else if (verb == "RMD") {
                reply(QDir().rmdir(real(arg)) ? "250 ok" : "550 pas vide");
            } else if (verb == "DELE") {
                reply(QFile::remove(real(arg)) ? "250 ok" : "550 absent");
            } else if (verb == "RNFR") {
                from = real(arg);
                reply("350 vers");
            } else if (verb == "RNTO") {
                reply(QFile::rename(from, real(arg)) ? "250 ok" : "550 refuse");
            } else if (verb == "QUIT") {
                reply("221 bye");
                control->disconnectFromHost();
            } else {
                reply(verb == "TYPE" ? "200 ok" : "502 non");
            }
        }
        QByteArray extra() const { return cwd == QLatin1String("/") ? server->extraListing : QByteArray(); }

        FakeFtpServer *server;
        QTcpSocket *control;
        QTcpServer *data = nullptr;
        QString cwd = QStringLiteral("/");
        QString from;
    };

    QString m_root;

public:
    QByteArray extraListing;   // lignes ajoutées à la liste de la racine
};
