// Tests d'AiIndicator : états de l'IA dans la barre d'état, test de connexion au clic.

#include "FakeAiServer.h"

#include "ai/AiClient.h"
#include "ui/AiIndicator.h"

#include <QSignalSpy>
#include <QTest>

namespace {

AiSettings settingsFor(const FakeAiServer &server, const QString &model = QStringLiteral("modele-test"))
{
    AiSettings s;
    s.url = server.url();
    s.model = model;
    s.apiKey = QStringLiteral("sk-secret");
    return s;
}

} // namespace

class TestAiIndicator : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void nonConfigureePuisPrete()
    {
        FakeAiServer server;
        AiClient client;
        AiIndicator indicator(&client);
        QCOMPARE(indicator.state(), AiIndicator::State::Unconfigured);
        QVERIFY(indicator.text().contains(QStringLiteral("○")));
        QVERIFY(indicator.toolTip().contains("config.json"));

        indicator.setSettings(settingsFor(server));
        QCOMPARE(indicator.state(), AiIndicator::State::Ready);
        QVERIFY(indicator.text().contains("modele-test"));
        QVERIFY(indicator.toolTip().contains(server.url()));
        QVERIFY(!indicator.toolTip().contains("sk-secret"));
        QCOMPARE(server.requestCount(), 0);   // aucun appel réseau sans action

        indicator.setSettings(AiSettings{});
        QCOMPARE(indicator.state(), AiIndicator::State::Unconfigured);
    }

    void enCoursPuisErreurPuisPrete()
    {
        FakeAiServer server;
        server.status = 401;
        server.body = R"({"error":{"message":"Incorrect API key"}})";
        AiClient client;
        AiIndicator indicator(&client);
        indicator.setSettings(settingsFor(server));
        QSignalSpy failed(&client, &AiClient::failed);
        QVERIFY(client.chat(settingsFor(server), {}));
        QCOMPARE(indicator.state(), AiIndicator::State::Busy);
        QVERIFY(failed.wait(5000));
        QCOMPARE(indicator.state(), AiIndicator::State::Error);
        QVERIFY(indicator.text().contains(QStringLiteral("✕")));
        QVERIFY(indicator.toolTip().contains("Incorrect API key"));

        server.status = 200;
        server.body = R"({"choices":[{"message":{"content":"ok"}}]})";
        QSignalSpy done(&client, &AiClient::chatFinished);
        QVERIFY(client.chat(settingsFor(server), {}));
        QVERIFY(done.wait(5000));
        QCOMPARE(indicator.state(), AiIndicator::State::Ready);
    }

    void clicTesteLaConnexion()
    {
        FakeAiServer server;
        server.body = R"({"data":[{"id":"modele-test"},{"id":"autre"}]})";
        AiClient client;
        AiIndicator indicator(&client);
        indicator.setSettings(settingsFor(server));
        QSignalSpy listed(&client, &AiClient::modelsListed);
        Q_EMIT indicator.clicked();
        QVERIFY(listed.wait(5000));
        QCOMPARE(server.last().path, QByteArray("/v1/models"));
        QCOMPARE(indicator.state(), AiIndicator::State::Ready);

        // Modèle absent de la liste du serveur.
        indicator.setSettings(settingsFor(server, QStringLiteral("inconnu")));
        indicator.testConnection();
        QVERIFY(listed.wait(5000));
        QCOMPARE(indicator.state(), AiIndicator::State::Error);
        QVERIFY(indicator.lastError().contains("inconnu"));

        // Clé refusée.
        server.status = 401;
        server.body = R"({"error":{"message":"Incorrect API key"}})";
        QSignalSpy failed(&client, &AiClient::failed);
        indicator.setSettings(settingsFor(server));
        indicator.testConnection();
        QVERIFY(failed.wait(5000));
        QCOMPARE(indicator.state(), AiIndicator::State::Error);
    }

    void clicSansConfigurationSansRequete()
    {
        AiClient client;
        AiIndicator indicator(&client);
        indicator.testConnection();
        QVERIFY(!client.isBusy());
        QCOMPARE(indicator.state(), AiIndicator::State::Unconfigured);
    }
};

QTEST_MAIN(TestAiIndicator)
#include "tst_aiindicator.moc"
