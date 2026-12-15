// Tests de MailIndicator : états de la connexion mail dans la barre d'état, erreur sans mot de
// passe, et intégration à la fenêtre (aucune connexion au démarrage, clic : page des mails).

#include "FakeImapServer.h"

#include "app/MainWindow.h"
#include "mail/ImapClient.h"
#include "ui/MailIndicator.h"
#include "ui/MailView.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using State = MailIndicator::State;

namespace {

MailSettings settingsFor(const FakeImapServer &server)
{
    MailSettings s;
    s.host = QStringLiteral("127.0.0.1");
    s.port = server.port();
    s.user = QStringLiteral("u@example.org");
    s.password = QStringLiteral("secret");
    s.security = QStringLiteral("none");
    return s;
}

} // namespace

class TestMailIndicator : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void etats()
    {
        FakeImapServer server;
        ImapClient client;
        MailIndicator indicator;
        indicator.setClient(&client);
        QCOMPARE(indicator.state(), State::Unconfigured);
        QVERIFY(indicator.text().contains(QStringLiteral("○")));
        QVERIFY(indicator.toolTip().contains("config.json"));

        indicator.setSettings(settingsFor(server));
        QCOMPARE(indicator.state(), State::Disconnected);
        QCOMPARE(server.connections, 0);   // il montre, il ne connecte pas

        client.open(settingsFor(server));
        QCOMPARE(indicator.state(), State::Connecting);
        QVERIFY(indicator.text().contains(QStringLiteral("…")));
        QTRY_COMPARE_WITH_TIMEOUT(indicator.state(), State::Connected, 5000);
        QVERIFY(indicator.text().contains(QStringLiteral("●")));
        QVERIFY(indicator.toolTip().contains("127.0.0.1"));
        QVERIFY(!indicator.toolTip().contains("secret"));

        client.close();
        QCOMPARE(indicator.state(), State::Disconnected);
        indicator.setSettings(MailSettings{});
        QCOMPARE(indicator.state(), State::Unconfigured);
    }

    void echecPuisReprise()
    {
        FakeImapServer server;
        server.loginError = "identifiants <b>secret</b>";
        ImapClient client;
        MailIndicator indicator;
        indicator.setClient(&client);
        indicator.setSettings(settingsFor(server));
        client.open(settingsFor(server));
        QTRY_COMPARE_WITH_TIMEOUT(indicator.state(), State::Error, 5000);
        QVERIFY(indicator.text().contains(QStringLiteral("✕")));
        QVERIFY(!indicator.toolTip().contains("secret"));
        QVERIFY(!indicator.toolTip().contains("<b>"));   // texte du serveur : jamais du HTML

        server.loginError.clear();
        client.open(settingsFor(server));
        QTRY_COMPARE_WITH_TIMEOUT(indicator.state(), State::Connected, 5000);
    }

    // Fermé par le serveur après une inactivité : pas un échec.
    void fermeParLeServeur()
    {
        FakeImapServer server;
        ImapClient client;
        MailIndicator indicator;
        indicator.setClient(&client);
        indicator.setSettings(settingsFor(server));
        client.open(settingsFor(server));
        QTRY_VERIFY_WITH_TIMEOUT(indicator.state() == State::Connected && !client.isBusy(), 5000);
        server.dropClient();
        QTRY_COMPARE_WITH_TIMEOUT(indicator.state(), State::Disconnected, 5000);
    }

    void dansLaFenetre()
    {
        FakeImapServer server;
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{\"mail\": {\"host\": \"127.0.0.1\", \"port\": " + QByteArray::number(server.port())
                   + ", \"user\": \"u@example.org\", \"password\": \"secret\", \"security\": \"none\"}}");
        file.close();
        MainWindow window(path);
        window.show();
        MailIndicator *indicator = window.mailIndicator();
        QCOMPARE(indicator->state(), State::Disconnected);
        QVERIFY(!window.mailView());
        QCOMPARE(server.connections, 0);

        QTest::mouseClick(indicator, Qt::LeftButton);
        QVERIFY(window.mailView() && window.mailView()->isVisible());
        QTRY_COMPARE_WITH_TIMEOUT(indicator->state(), State::Connected, 5000);
        QTest::mouseClick(indicator, Qt::LeftButton);
        QVERIFY(!window.mailView()->isVisible());
        QCOMPARE(indicator->state(), State::Disconnected);
    }
};

QTEST_MAIN(TestMailIndicator)
#include "tst_mailindicator.moc"
