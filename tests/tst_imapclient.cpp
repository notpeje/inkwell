// Tests d'ImapClient (faux serveur local) : dossiers, liste, message, aucune commande qui
// modifie, erreurs (identification, silence, coupure), reconnexion, mot de passe jamais
// envoyé en clair ni vers un certificat refusé.

#include "FakeImapServer.h"

#include "mail/ImapClient.h"

#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QSslCertificate>
#include <QSslKey>
#include <QSslServer>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

namespace {

MailSettings settingsFor(int port)
{
    MailSettings s;
    s.host = QStringLiteral("127.0.0.1");
    s.port = port;
    s.user = QStringLiteral("u@example.org");
    s.password = QStringLiteral("mot\"de\\passe");
    s.security = QStringLiteral("none");
    return s;
}

} // namespace

class TestImapClient : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void dossiersListeMessage()
    {
        FakeImapServer server;
        ImapClient client;
        QSignalSpy folders(&client, &ImapClient::foldersListed);
        QSignalSpy listed(&client, &ImapClient::messagesListed);
        QSignalSpy loaded(&client, &ImapClient::messageLoaded);
        QSignalSpy failed(&client, &ImapClient::failed);
        client.open(settingsFor(server.port()));
        QVERIFY(folders.wait(5000));
        const auto list = folders.first().first().value<QList<MailFolder>>();
        QCOMPARE(list.size(), 3);
        QCOMPARE(list[0].rawName, QByteArray("INBOX"));
        QVERIFY(!list[1].selectable);
        QCOMPARE(list[2].name, QStringLiteral("Envoyés"));

        client.selectFolder("INBOX");
        QVERIFY(listed.wait(5000));
        const auto messages = listed.first().at(1).value<QList<MailHeader>>();
        QCOMPARE(messages.size(), 2);
        QCOMPARE(messages[0].uid, 12u);   // le plus récent d'abord
        QCOMPARE(messages[0].subject, QStringLiteral("Réunion"));
        QCOMPARE(messages[0].from, QStringLiteral("René <rene@example.org>"));
        QVERIFY(!messages[0].seen);
        QVERIFY(messages[1].seen);

        client.fetchMessage(12);
        QVERIFY(loaded.wait(5000));
        QCOMPARE(loaded.first().at(0).toUInt(), 12u);
        QCOMPARE(loaded.first().at(1).toByteArray(), server.messages[1].raw);
        QCOMPARE(loaded.first().at(2).toBool(), false);

        client.selectFolder("Envoy&AOk-s");
        QVERIFY(listed.wait(5000));
        QCOMPARE(listed.last().at(2).toInt(), 0);
        client.close();
        QTRY_COMPARE_WITH_TIMEOUT(server.commands.last(), QByteArray("LOGOUT"), 5000);
        QCOMPARE(failed.size(), 0);

        // Lecture seule : uniquement ces commandes, jamais de BODY[] sans PEEK.
        QCOMPARE(server.commands.first(), QByteArray("LOGIN \"u@example.org\" \"mot\\\"de\\\\passe\""));
        for (const QByteArray &command : std::as_const(server.commands)) {
            const bool allowed = command.startsWith("LOGIN ") || command.startsWith("LIST ")
                                 || command.startsWith("EXAMINE ") || command.startsWith("FETCH ")
                                 || command.startsWith("UID FETCH ") || command == "LOGOUT";
            QVERIFY2(allowed, command.constData());
            if (command.contains("BODY"))
                QVERIFY2(command.count("BODY") == command.count("BODY.PEEK["), command.constData());
        }
    }

    void seulementLesPlusRecents()
    {
        FakeImapServer server;
        const QByteArray raw = server.messages.first().raw;
        server.messages.clear();
        for (quint32 i = 1; i <= 130; ++i)
            server.messages.append({i, "", raw});
        ImapClient client;
        QSignalSpy folders(&client, &ImapClient::foldersListed);
        QSignalSpy listed(&client, &ImapClient::messagesListed);
        client.open(settingsFor(server.port()));
        QVERIFY(folders.wait(5000));
        client.selectFolder("INBOX");
        QVERIFY(listed.wait(5000));
        const auto messages = listed.first().at(1).value<QList<MailHeader>>();
        QCOMPARE(messages.size(), ImapClient::MaxMessages);
        QCOMPARE(messages.first().uid, 130u);
        QCOMPARE(messages.last().uid, 31u);
        QCOMPARE(listed.first().at(2).toInt(), 130);
    }

    void identificationRefusee()
    {
        FakeImapServer server;
        server.loginError = "refus pour mot\"de\\passe";
        ImapClient client;
        QSignalSpy failed(&client, &ImapClient::failed);
        client.open(settingsFor(server.port()));
        QVERIFY(failed.wait(5000));
        const QString error = failed.first().first().toString();
        QVERIFY(error.contains("identification"));
        QVERIFY2(!error.contains("passe"), qPrintable(error));   // même renvoyé par le serveur
        QVERIFY(!client.isBusy());
    }

    void motDePasseAccentue()
    {
        FakeImapServer server;
        ImapClient client;
        QSignalSpy folders(&client, &ImapClient::foldersListed);
        MailSettings s = settingsFor(server.port());
        s.password = QStringLiteral("été");
        client.open(s);
        QVERIFY(folders.wait(5000));
        QCOMPARE(server.credentials, QByteArray(1, '\0') + "u@example.org" + QByteArray(1, '\0') + "été");
    }

    void retourALaLigneRefuse()
    {
        FakeImapServer server;
        ImapClient client;
        QSignalSpy failed(&client, &ImapClient::failed);
        MailSettings s = settingsFor(server.port());
        s.password = QStringLiteral("x\r\na9 DELETE INBOX");
        client.open(s);
        QVERIFY(failed.wait(5000));
        QTest::qWait(50);
        QVERIFY(server.commands.isEmpty());
    }

    void silencePuisCoupure()
    {
        FakeImapServer server;
        server.silent = true;
        ImapClient client;
        client.setTimeout(200);
        QSignalSpy failed(&client, &ImapClient::failed);
        client.open(settingsFor(server.port()));
        QVERIFY(failed.wait(5000));
        QVERIFY(failed.first().first().toString().contains("pas de réponse"));

        server.silent = false;
        server.dropOn = "EXAMINE";
        client.setTimeout(5000);
        QSignalSpy folders(&client, &ImapClient::foldersListed);
        client.open(settingsFor(server.port()));
        QVERIFY(folders.wait(5000));
        client.selectFolder("INBOX");
        QVERIFY(failed.wait(5000));
        QVERIFY(failed.last().first().toString().contains("fermée"));
        QVERIFY(!client.isBusy());
    }

    void reconnexionApresInactivite()
    {
        FakeImapServer server;
        ImapClient client;
        QSignalSpy folders(&client, &ImapClient::foldersListed);
        QSignalSpy listed(&client, &ImapClient::messagesListed);
        QSignalSpy loaded(&client, &ImapClient::messageLoaded);
        QSignalSpy failed(&client, &ImapClient::failed);
        client.open(settingsFor(server.port()));
        QVERIFY(folders.wait(5000));
        client.selectFolder("INBOX");
        QVERIFY(listed.wait(5000));
        server.dropClient();
        QTest::qWait(100);
        QCOMPARE(failed.size(), 0);
        client.fetchMessage(11);
        QVERIFY(loaded.wait(5000));
        QCOMPARE(server.connections, 2);
        QCOMPARE(listed.size(), 1);   // dossier rouvert sans relire la liste
    }

    void dernierChoixSeulement()
    {
        FakeImapServer server;
        ImapClient client;
        QSignalSpy folders(&client, &ImapClient::foldersListed);
        QSignalSpy listed(&client, &ImapClient::messagesListed);
        client.open(settingsFor(server.port()));
        QVERIFY(folders.wait(5000));
        client.selectFolder("INBOX");
        client.selectFolder("Envoy&AOk-s");
        QVERIFY(listed.wait(5000));
        QTest::qWait(100);
        QCOMPARE(listed.size(), 1);
        QCOMPARE(listed.first().first().toByteArray(), QByteArray("Envoy&AOk-s"));
    }

    void sansChiffrementLocalSeulement()
    {
        QVERIFY(ImapClient::isLocalHost(QStringLiteral("localhost")));
        QVERIFY(ImapClient::isLocalHost(QStringLiteral("::1")));
        QVERIFY(!ImapClient::isLocalHost(QStringLiteral("imap.example.org")));
        QVERIFY(!ImapClient::isLocalHost(QStringLiteral("localhost.example.org")));
        ImapClient client;
        QSignalSpy failed(&client, &ImapClient::failed);
        MailSettings s = settingsFor(143);
        s.host = QStringLiteral("imap.example.org");
        client.open(s);
        QCOMPARE(failed.size(), 1);   // aussitôt, sans connexion
        QVERIFY(!client.isBusy());
    }

    void rienEnClairSiTlsDemande()
    {
        FakeImapServer server;
        ImapClient client;
        client.setTimeout(3000);
        QSignalSpy failed(&client, &ImapClient::failed);
        MailSettings s = settingsFor(server.port());
        s.security = QStringLiteral("tls");
        client.open(s);
        QVERIFY(failed.wait(8000));
        QVERIFY(!server.received.contains("LOGIN"));
        QVERIFY(!server.received.contains("passe"));
    }

    void certificatRefuse()
    {
        // Certificat autosigné créé pour le test : aucune clé dans le dépôt.
        const QString openssl = QStandardPaths::findExecutable(QStringLiteral("openssl"));
        if (openssl.isEmpty() || !QSslSocket::supportsSsl())
            QSKIP("openssl absent");
        QTemporaryDir dir;
        const QString keyPath = dir.filePath(QStringLiteral("cle.pem"));
        const QString certPath = dir.filePath(QStringLiteral("cert.pem"));
        QCOMPARE(QProcess::execute(openssl, {"req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-quiet",
                                             "-subj", "/CN=127.0.0.1", "-addext", "subjectAltName=IP:127.0.0.1",
                                             "-keyout", keyPath, "-out", certPath}), 0);
        QFile keyFile(keyPath);
        QVERIFY(keyFile.open(QIODevice::ReadOnly));
        QSslConfiguration configuration = QSslConfiguration::defaultConfiguration();
        configuration.setPrivateKey(QSslKey(&keyFile, QSsl::Rsa));
        configuration.setLocalCertificateChain(QSslCertificate::fromPath(certPath));
        QSslServer server;
        server.setSslConfiguration(configuration);
        QByteArray received;
        connect(&server, &QSslServer::pendingConnectionAvailable, &server, [&] {
            QTcpSocket *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [&received, socket] { received += socket->readAll(); });
            socket->write("* OK pret\r\n");
        });
        QVERIFY(server.listen(QHostAddress::LocalHost));

        ImapClient client;
        QSignalSpy failed(&client, &ImapClient::failed);
        MailSettings s = settingsFor(server.serverPort());
        s.security = QStringLiteral("tls");
        client.open(s);
        QVERIFY(failed.wait(8000));
        QTest::qWait(100);
        QVERIFY2(received.isEmpty(), received.constData());
        const QString error = failed.first().first().toString();
        QVERIFY2(error.contains("certificate", Qt::CaseInsensitive) || error.contains("certificat"), qPrintable(error));
    }
};

QTEST_GUILESS_MAIN(TestImapClient)
#include "tst_imapclient.moc"
