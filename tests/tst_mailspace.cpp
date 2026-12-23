// Appli « Mail » contre un faux serveur IMAP et un faux serveur SMTP.

#include "FakeMailServer.h"

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "mail/MailComposer.h"
#include "mail/MailListModel.h"
#include "mail/MailReader.h"
#include "mail/MailSpace.h"
#include "ui/AppBar.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListView>
#include <QListWidget>
#include <QProcess>
#include <QSignalSpy>
#include <QSslCertificate>
#include <QSslKey>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class TestMailSpace : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;
    std::unique_ptr<FakeImapServer> m_imap;
    std::unique_ptr<FakeSmtpServer> m_smtp;
    std::unique_ptr<MainWindow> m_window;
    MailSpace *m_space = nullptr;

    static QByteArray mail(const QByteArray &from, const QByteArray &subject, const QByteArray &text)
    {
        return "From: " + from + "\r\nTo: moi@m.fr\r\nSubject: " + subject
               + "\r\nMessage-ID: <" + subject + "@x>\r\nDate: Wed, 23 Dec 2026 18:00:00 +0100\r\n\r\n" + text + "\r\n";
    }
    void start(const QString &password = QStringLiteral("p\"w"))
    {
        const QString config = m_tmp->filePath(QStringLiteral("config.json"));
        const QJsonObject o{{QStringLiteral("name"), QStringLiteral("Moi")},
                            {QStringLiteral("address"), QStringLiteral("moi@m.fr")},
                            {QStringLiteral("password"), password},
                            {QStringLiteral("imapHost"), QStringLiteral("127.0.0.1")},
                            {QStringLiteral("imapPort"), m_imap->serverPort()},
                            {QStringLiteral("imapSecurity"), QStringLiteral("none")},
                            {QStringLiteral("smtpHost"), QStringLiteral("127.0.0.1")},
                            {QStringLiteral("smtpPort"), m_smtp->serverPort()},
                            {QStringLiteral("smtpSecurity"), QStringLiteral("none")}};
        QFile f(config);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(QJsonObject{{QStringLiteral("mail"), o}}).toJson());
        f.close();
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        m_window = std::make_unique<MainWindow>(config);
        m_window->show();
        QCOMPARE(m_window->mailSpace(), nullptr);   // rien avant le premier affichage
        QVERIFY(m_imap->commands.isEmpty());
        QVERIFY(m_window->commands()->run(QStringLiteral("app:mail")));
        m_space = qobject_cast<MailSpace *>(m_window->mailSpace());
        QVERIFY(m_space);
        m_space->setConfirm([](const QString &) { return true; });
    }
    void open(int row) { m_space->messageView()->setCurrentIndex(m_space->messages()->index(row)); }

private Q_SLOTS:
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        m_imap = std::make_unique<FakeImapServer>();
        m_smtp = std::make_unique<FakeSmtpServer>();
        m_imap->folders["INBOX"] = {{3, mail("=?utf-8?Q?Zo=C3=A9?= <z@z.fr>", "ancien", "vieux"), {"\\Seen"}},
                                    {5, mail("p@p.fr", "neuf", "coucou"), {}},
                                    {6, mail("p@p.fr", "efface", "x"), {"\\Deleted"}}};
    }
    void cleanup()
    {
        m_window.reset();
        m_smtp.reset();
        m_imap.reset();
        m_tmp.reset();
    }

    void lire()
    {
        start();
        QTRY_COMPARE(m_space->messages()->rowCount(), 2);
        QCOMPARE(m_imap->login, QByteArray("\"moi@m.fr\" \"p\\\"w\""));
        // Dossiers : réception en tête, non sélectionnable caché, nom décodé.
        QCOMPARE(m_space->folderView()->count(), 3);
        QCOMPARE(m_space->folderView()->item(1)->text(), QStringLiteral("Envoyés"));
        QCOMPARE(m_space->messages()->message(0).subject, QStringLiteral("neuf"));
        QCOMPARE(m_space->messages()->message(1).from.name, QStringLiteral("Zoé"));
        AppButton *icon = m_window->appBar()->button(AppBar::App::Mail);
        QCOMPARE(icon->badge(), 1);

        open(0);
        QTRY_VERIFY(m_space->reader()->hasMessage());
        QCOMPARE(m_space->reader()->text(), QStringLiteral("coucou"));
        QTRY_VERIFY(m_imap->folders["INBOX"].at(1).flags.contains("\\Seen"));
        QCOMPARE(icon->badge(), 0);
        m_space->markCurrentUnread();
        QTRY_VERIFY(!m_imap->folders["INBOX"].at(1).flags.contains("\\Seen"));
        QCOMPARE(icon->badge(), 1);

        m_space->messages()->setFilter(QStringLiteral("zoé"));
        QCOMPARE(m_space->messages()->rowCount(), 1);
    }

    void motDePasseAccentue()
    {
        start(QStringLiteral("clé"));   // passe par un littéral
        QTRY_COMPARE(m_space->messages()->rowCount(), 2);
        QCOMPARE(m_imap->login, QByteArray("\"moi@m.fr\" {4}\r\ncl\xc3\xa9"));
    }

    void changerViteDeDossier()
    {
        start();
        QTRY_COMPARE(m_space->messages()->rowCount(), 2);
        m_imap->folders["Corbeille"] = {{1, mail("c@c.fr", "jete", "z"), {}}};
        for (const int row : {2, 0, 2, 0, 2})
            m_space->folderView()->setCurrentRow(row);
        QTRY_VERIFY(!m_space->client()->isBusy());
        QCOMPARE(m_space->messages()->rowCount(), 1);
        QCOMPARE(m_space->messages()->message(0).subject, QStringLiteral("jete"));
    }

    void supprimer_data()
    {
        QTest::addColumn<QByteArray>("capabilities");
        QTest::newRow("MOVE") << QByteArray("IMAP4rev1 MOVE");
        QTest::newRow("UIDPLUS") << QByteArray("IMAP4rev1 UIDPLUS");
        QTest::newRow("sans") << QByteArray("IMAP4rev1");
    }
    void supprimer()
    {
        QFETCH(QByteArray, capabilities);
        m_imap->capabilities = capabilities;
        start();
        QTRY_COMPARE(m_space->messages()->rowCount(), 2);
        open(0);
        QTRY_VERIFY(m_space->reader()->hasMessage());
        m_space->deleteCurrent();
        QTRY_COMPARE(m_space->messages()->rowCount(), 1);
        QCOMPARE(m_imap->folders["Corbeille"].size(), 1);
        // Le voisin s'ouvre.
        QTRY_COMPARE(m_space->reader()->text(), QStringLiteral("vieux"));
        QTRY_VERIFY(!m_space->client()->isBusy());
        QVERIFY(!m_imap->commands.contains("EXPUNGE"));   // jamais de purge générale
        QCOMPARE(m_imap->commands.contains("UID EXPUNGE 5"), capabilities.contains("UIDPLUS"));
    }

    void repondreEtEnvoyer()
    {
        if (QStandardPaths::findExecutable(QStringLiteral("curl")).isEmpty())
            QSKIP("curl absent");
        start();
        QTRY_COMPARE(m_space->messages()->rowCount(), 2);
        open(0);
        QTRY_VERIFY(m_space->reader()->hasMessage());
        m_space->reply(false);
        QVERIFY(m_space->isWriting());
        MailDraft draft = m_space->composer()->draft();
        QCOMPARE(draft.to, QStringLiteral("p@p.fr"));
        QCOMPARE(draft.inReplyTo, QByteArray("<neuf@x>"));
        draft.text.prepend(QStringLiteral("Merci é\n.\n"));
        draft.bcc = QStringLiteral("cache@c.fr");
        m_space->composer()->setDraft(draft);
        m_space->sendDraft();
        QTRY_VERIFY_WITH_TIMEOUT(!m_space->isWriting(), 10000);
        QCOMPARE(m_smtp->sender, QByteArray("<moi@m.fr>"));
        QCOMPARE(m_smtp->recipients, QByteArrayList({"<p@p.fr>", "<cache@c.fr>"}));
        const MimeMessage sent = MimeMessage::parse(m_smtp->message);
        QCOMPARE(sent.subject, QStringLiteral("Re: neuf"));
        QVERIFY(sent.text.startsWith(QStringLiteral("Merci é\n.\n")));
        QTRY_COMPARE(m_imap->folders["Envoy&AOk-s"].size(), 1);
        QCOMPARE(MimeMessage::parse(m_imap->folders["Envoy&AOk-s"].at(0).raw).subject, QStringLiteral("Re: neuf"));
        QTRY_VERIFY(m_imap->folders["INBOX"].at(1).flags.contains("\\Answered"));
    }

    void envoiRefuse()
    {
        if (QStandardPaths::findExecutable(QStringLiteral("curl")).isEmpty())
            QSKIP("curl absent");
        m_smtp->refuse = true;
        start();
        QTRY_COMPARE(m_space->messages()->rowCount(), 2);
        // Sans la fenêtre d'erreur, modale.
        disconnect(m_space, &AppSpace::errorOccurred, nullptr, nullptr);
        QSignalSpy errors(m_space, &AppSpace::errorOccurred);
        m_space->write();
        MailDraft draft;
        draft.to = QStringLiteral("a@b.fr");
        draft.subject = QStringLiteral("s");
        draft.text = QStringLiteral("précieux");
        m_space->composer()->setDraft(draft);
        m_space->sendDraft();
        QTRY_COMPARE_WITH_TIMEOUT(errors.size(), 1, 10000);
        QVERIFY(m_space->isWriting());   // le texte est gardé
        QCOMPARE(m_space->composer()->draft().text, QStringLiteral("précieux"));
        QVERIFY(m_space->composer()->isEnabled());
    }

    void brouillonProtege()
    {
        start();
        QTRY_COMPARE(m_space->messages()->rowCount(), 2);
        m_space->write();
        MailDraft draft;
        m_space->composer()->setDraft(draft);
        m_space->composer()->addAttachments({QStringLiteral("/tmp/x")});
        m_space->setConfirm([](const QString &) { return false; });
        QVERIFY(!m_window->close());
        QVERIFY(m_window->isVisible());
        m_space->setConfirm([](const QString &) { return true; });
        QVERIFY(m_window->close());
    }

    void refusEtReconnexion()
    {
        m_imap->refuseLogin = true;
        start();
        QTRY_VERIFY(m_space->reader()->notice().contains(QStringLiteral("mot de passe refusé")));
        QVERIFY(!m_space->client()->isOpen());
        m_imap->refuseLogin = false;
        m_space->refresh();
        QTRY_COMPARE(m_space->messages()->rowCount(), 2);
        // Coupure : la liste reste, « Relever » reconnecte.
        m_imap->socket->abort();
        QTRY_VERIFY(!m_space->client()->isOpen());
        QCOMPARE(m_space->messages()->rowCount(), 2);
        m_space->refresh();
        QTRY_VERIFY(m_space->client()->isReady() && !m_space->client()->isBusy());
        QCOMPARE(m_space->messages()->rowCount(), 2);
    }

    void certificat_data()
    {
        QTest::addColumn<bool>("starttls");
        QTest::newRow("ssl") << false;
        QTest::newRow("starttls") << true;
    }
    void certificat()
    {
        QFETCH(bool, starttls);
        const QString cert = m_tmp->filePath(QStringLiteral("c.pem")), key = m_tmp->filePath(QStringLiteral("k.pem"));
        if (QProcess::execute(QStringLiteral("openssl"),
                              {QStringLiteral("req"), QStringLiteral("-x509"), QStringLiteral("-newkey"), QStringLiteral("rsa:2048"),
                               QStringLiteral("-nodes"), QStringLiteral("-days"), QStringLiteral("2"), QStringLiteral("-subj"),
                               QStringLiteral("/CN=localhost"), QStringLiteral("-addext"), QStringLiteral("subjectAltName=DNS:localhost"),
                               QStringLiteral("-keyout"), key, QStringLiteral("-out"), cert}) != 0)
            QSKIP("openssl absent");
        QFile keyFile(key);
        QVERIFY(keyFile.open(QIODevice::ReadOnly));
        const QList<QSslCertificate> certificates = QSslCertificate::fromPath(cert);
        m_imap->tls.setLocalCertificate(certificates.first());
        m_imap->tls.setPrivateKey(QSslKey(keyFile.readAll(), QSsl::Rsa));
        m_imap->implicitTls = !starttls;
        MailSettings s;
        s.address = QStringLiteral("moi@m.fr");
        s.password = QStringLiteral("secret");
        s.imapHost = QStringLiteral("localhost");
        s.imapPort = m_imap->serverPort();
        s.imapSecurity = starttls ? MailSettings::Security::StartTls : MailSettings::Security::Ssl;

        // Autorité inconnue : refusé, et le mot de passe n'est pas parti.
        ImapClient client;
        QSignalSpy failed(&client, &ImapClient::failed);
        client.open(s);
        QTRY_COMPARE(failed.size(), 1);
        QVERIFY(failed.first().first().toString().contains(QStringLiteral("certificat")));
        QVERIFY(m_imap->login.isEmpty());

        // Autorité connue : la boîte s'ouvre.
        QSslConfiguration trusted = QSslConfiguration::defaultConfiguration();
        trusted.setCaCertificates(certificates);
        client.setSslConfiguration(trusted);
        QSignalSpy folders(&client, &ImapClient::foldersListed);
        client.open(s);
        QTRY_COMPARE(folders.size(), 1);
        QVERIFY(m_imap->login.contains("secret"));

        // Certificat valable, mais pour un autre nom.
        s.imapHost = QStringLiteral("127.0.0.1");
        client.open(s);
        QTRY_COMPARE(failed.size(), 2);
    }

    void reponsesSansFin_data()
    {
        QTest::addColumn<bool>("folders");
        QTest::newRow("dossiers") << true;
        QTest::newRow("messages") << false;
    }
    void reponsesSansFin()
    {
        QFETCH(bool, folders);
        if (folders)
            m_imap->listReply = QByteArray("* LIST () \"/\" abc\r\n").repeated(50000);
        MailSettings s;
        s.imapHost = QStringLiteral("127.0.0.1");
        s.imapPort = m_imap->serverPort();
        s.imapSecurity = MailSettings::Security::None;
        s.user = s.password = QStringLiteral("x");
        ImapClient client;
        QSignalSpy failed(&client, &ImapClient::failed);
        QSignalSpy listed(&client, &ImapClient::foldersListed);
        client.open(s);
        if (!folders) {
            QTRY_COMPARE(listed.size(), 1);
            m_imap->extraFetch = QByteArray("* 1 FETCH (UID 9 BODY[HEADER.FIELDS (FROM)] \"Subject: x\")\r\n").repeated(5000);
            client.list("INBOX", 10);
        }
        QTRY_COMPARE(failed.size(), 1);
        QVERIFY(failed.first().first().toString().contains(QStringLiteral("démesurée")));
        QVERIFY(!client.isOpen());
    }

    void jamaisEnClairAilleurs()
    {
        MailSettings s;
        s.imapHost = QStringLiteral("imap.example.org");
        s.imapSecurity = MailSettings::Security::None;
        ImapClient client;
        QSignalSpy failed(&client, &ImapClient::failed);
        client.open(s);
        QCOMPARE(failed.size(), 1);
        QVERIFY(!client.isOpen());
    }
};

QTEST_MAIN(TestMailSpace)
#include "tst_mailspace.moc"
