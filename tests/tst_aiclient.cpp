// Tests d'AiClient contre un faux serveur local : requête envoyée (chemin, en-têtes,
// corps), réponse lue, erreurs HTTP, délai dépassé, IA non configurée.

#include "FakeAiServer.h"

#include "ai/AiClient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>

namespace {

AiSettings settingsFor(const FakeAiServer &server, const QString &key = QStringLiteral("sk-secret"))
{
    AiSettings s;
    s.url = server.url();
    s.model = QStringLiteral("modele-test");
    s.apiKey = key;
    return s;
}

QJsonArray oneMessage()
{
    return {QJsonObject{{"role", "user"}, {"content", "bonjour"}}};
}

} // namespace

class TestAiClient : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void endpoint()
    {
        QCOMPARE(AiClient::endpoint("https://api.openai.com/v1", "chat/completions").toString(),
                 QStringLiteral("https://api.openai.com/v1/chat/completions"));
        QCOMPARE(AiClient::endpoint("http://localhost:11434/v1/", "/models").toString(),
                 QStringLiteral("http://localhost:11434/v1/models"));
        QVERIFY(!AiClient::endpoint("file:///etc", "models").isValid());
        QVERIFY(!AiClient::endpoint("api.openai.com/v1", "models").isValid());
        QVERIFY(!AiClient::endpoint("", "models").isValid());
    }

    void lectureDesCorps()
    {
        QCOMPARE(AiClient::contentOf(R"({"choices":[{"message":{"content":"x = 1"}}]})"), QStringLiteral("x = 1"));
        QVERIFY(AiClient::contentOf(R"({"choices":[]})").isEmpty());
        QVERIFY(AiClient::contentOf("pas du json").isEmpty());
        QCOMPARE(AiClient::modelsOf(R"({"data":[{"id":"a"},{"id":"b"},{}]})"), (QStringList{"a", "b"}));
        QCOMPARE(AiClient::errorOf(R"({"error":{"message":"Clé invalide"}})"), QStringLiteral("Clé invalide"));
        QCOMPARE(AiClient::errorOf(R"({"error":"model not found"})"), QStringLiteral("model not found"));
        QVERIFY(AiClient::errorOf("{}").isEmpty());
    }

    void envoieLaConversation()
    {
        FakeAiServer server;
        server.body = R"({"choices":[{"message":{"role":"assistant","content":"// commenté"}}]})";
        AiClient client;
        QSignalSpy done(&client, &AiClient::chatFinished);
        QSignalSpy busy(&client, &AiClient::busyChanged);
        QVERIFY(client.chat(settingsFor(server), oneMessage()));
        QVERIFY(client.isBusy());
        QVERIFY(!client.chat(settingsFor(server), oneMessage()));   // une requête à la fois
        QVERIFY(done.wait(5000));
        QCOMPARE(done.first().first().toString(), QStringLiteral("// commenté"));
        QVERIFY(!client.isBusy());
        QCOMPARE(busy.size(), 2);

        const FakeAiServer::Request &r = server.last();
        QCOMPARE(r.method, QByteArray("POST"));
        QCOMPARE(r.path, QByteArray("/v1/chat/completions"));
        QCOMPARE(r.headers.value("authorization"), QByteArray("Bearer sk-secret"));
        QVERIFY(r.headers.value("content-type").startsWith("application/json"));
        const QJsonObject body = QJsonDocument::fromJson(r.body).object();
        QCOMPARE(body.value("model").toString(), QStringLiteral("modele-test"));
        QCOMPARE(body.value("messages").toArray(), oneMessage());
        QCOMPARE(body.value("stream").toBool(true), false);
    }

    void sansCleSansEnTeteAuthorization()
    {
        FakeAiServer server;
        AiClient client;
        QSignalSpy done(&client, &AiClient::chatFinished);
        QVERIFY(client.chat(settingsFor(server, QString()), oneMessage()));
        QVERIFY(done.wait(5000));
        QVERIFY(!server.last().headers.contains("authorization"));
    }

    void erreurHttpAvecMessage()
    {
        FakeAiServer server;
        server.status = 401;
        server.body = R"({"error":{"message":"Incorrect API key"}})";
        AiClient client;
        QSignalSpy failed(&client, &AiClient::failed);
        QVERIFY(client.chat(settingsFor(server), oneMessage()));
        QVERIFY(failed.wait(5000));
        const QString error = failed.first().first().toString();
        QVERIFY2(error.contains("401") && error.contains("Incorrect API key"), qPrintable(error));
        QVERIFY(!error.contains("sk-secret"));
    }

    void reponseIllisible()
    {
        FakeAiServer server;
        server.body = "<html>proxy</html>";
        AiClient client;
        QSignalSpy failed(&client, &AiClient::failed);
        QVERIFY(client.chat(settingsFor(server), oneMessage()));
        QVERIFY(failed.wait(5000));
        QVERIFY(failed.first().first().toString().contains("illisible"));
    }

    void serveurMuetDelaiDepasse()
    {
        FakeAiServer server;
        server.silent = true;
        AiClient client;
        client.setTimeout(300);
        QSignalSpy failed(&client, &AiClient::failed);
        QVERIFY(client.chat(settingsFor(server), oneMessage()));
        QVERIFY(failed.wait(5000));
        QVERIFY(!client.isBusy());
    }

    void serveurInjoignable()
    {
        AiSettings s;
        s.url = QStringLiteral("http://127.0.0.1:1/v1");
        s.model = QStringLiteral("m");
        AiClient client;
        QSignalSpy failed(&client, &AiClient::failed);
        QVERIFY(client.chat(s, oneMessage()));
        QVERIFY(failed.wait(5000));
    }

    void nonConfigureeOuUrlInvalide()
    {
        AiClient client;
        QSignalSpy failed(&client, &AiClient::failed);
        QVERIFY(!client.chat(AiSettings{}, oneMessage()));   // modèle vide
        QCOMPARE(failed.size(), 1);
        AiSettings s;
        s.url = QStringLiteral("ftp://exemple");
        s.model = QStringLiteral("m");
        QVERIFY(!client.chat(s, oneMessage()));
        QCOMPARE(failed.size(), 2);
        QVERIFY(!client.isBusy());
    }

    void listeDesModeles()
    {
        FakeAiServer server;
        server.body = R"({"object":"list","data":[{"id":"modele-test"},{"id":"autre"}]})";
        AiClient client;
        QSignalSpy listed(&client, &AiClient::modelsListed);
        QVERIFY(client.listModels(settingsFor(server)));
        QVERIFY(listed.wait(5000));
        QCOMPARE(listed.first().first().toStringList(), (QStringList{"modele-test", "autre"}));
        QCOMPARE(server.last().method, QByteArray("GET"));
        QCOMPARE(server.last().path, QByteArray("/v1/models"));
    }

    void annulationSansSignal()
    {
        FakeAiServer server;
        server.silent = true;
        AiClient client;
        QSignalSpy done(&client, &AiClient::chatFinished);
        QSignalSpy failed(&client, &AiClient::failed);
        QVERIFY(client.chat(settingsFor(server), oneMessage()));
        QTRY_COMPARE_WITH_TIMEOUT(server.requestCount(), 1, 5000);
        client.cancel();
        QVERIFY(!client.isBusy());
        QTest::qWait(100);
        QCOMPARE(done.size() + failed.size(), 0);
    }
};

QTEST_GUILESS_MAIN(TestAiClient)
#include "tst_aiclient.moc"
