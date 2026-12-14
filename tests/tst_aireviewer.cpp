// Tests d'AiReviewer (expliquer, vérifier) : conversation envoyée, lignes numérotées,
// origine de la page, réponse transmise, erreurs, refus avant envoi.

#include "FakeAiServer.h"

#include "ai/AiClient.h"
#include "ai/AiReviewer.h"
#include "editor/EditorTab.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>

namespace {

AiSettings settingsFor(const FakeAiServer &server)
{
    AiSettings s;
    s.url = server.url();
    s.model = QStringLiteral("modele-test");
    return s;
}

QString userContent(const QJsonArray &messages)
{
    return messages.at(1).toObject().value("content").toString();
}

} // namespace

class TestAiReviewer : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void numerotation()
    {
        QCOMPARE(AiReviewer::numbered("a\nb\n", 12), QStringLiteral("12| a\n13| b\n"));
        QCOMPARE(AiReviewer::numbered("a\r\nb", 1), QStringLiteral("1| a\n2| b"));
    }

    void conversations()
    {
        const QJsonArray explain =
            AiReviewer::buildMessages(AiReviewer::Task::Explain, "main.py", "python", "x = 1\n", 5);
        QCOMPARE(explain.size(), 2);
        QVERIFY(explain.at(0).toObject().value("content").toString().contains("expliques"));
        QVERIFY(userContent(explain).contains("Fichier : main.py"));
        QVERIFY(userContent(explain).contains("Langage : python"));
        QVERIFY(userContent(explain).endsWith("\n\nx = 1\n"));   // pas de numéros

        const QJsonArray check = AiReviewer::buildMessages(AiReviewer::Task::Check, {}, {}, "x = 1\n", 5);
        const QString system = check.at(0).toObject().value("content").toString();
        QVERIFY(system.contains("bugs"));
        QVERIFY(system.contains("Ignore le style"));
        QVERIFY(userContent(check).endsWith("\n\n5| x = 1\n"));   // numéros de l'éditeur
        QVERIFY(!userContent(check).contains("Fichier"));
        QVERIFY(userContent(check).contains("déduire"));
    }

    void verifierEnvoieEtTransmetLaReponse()
    {
        FakeAiServer server;
        server.body = R"({"choices":[{"message":{"content":"**ligne 2 — élevée** : division par zéro"}}]})";
        AiClient client;
        AiReviewer reviewer(&client);
        EditorTab editor;
        editor.forceLanguage(QStringLiteral("python"));
        editor.setText(QStringLiteral("a = 1\nb = a / 0\nc = 3\n"));
        editor.setSelection(0, 0, 2, 0);   // lignes 1 et 2 entières
        QSignalSpy started(&reviewer, &AiReviewer::started);
        QSignalSpy answered(&reviewer, &AiReviewer::answered);
        QVERIFY(reviewer.start(&editor, settingsFor(server), AiReviewer::Task::Check));
        QCOMPARE(started.size(), 1);
        QCOMPARE(started.first().at(0).toString(), QStringLiteral("Vérification"));
        QCOMPARE(started.first().at(1).toString(), QStringLiteral("sans titre, lignes 1 à 2"));
        QVERIFY(answered.wait(5000));
        QVERIFY(answered.first().first().toString().contains("division par zéro"));
        QVERIFY(!reviewer.isBusy());
        const QJsonArray sent = QJsonDocument::fromJson(server.last().body).object().value("messages").toArray();
        QVERIFY(userContent(sent).endsWith("1| a = 1\n2| b = a / 0\n"));
        QCOMPARE(editor.text(), QStringLiteral("a = 1\nb = a / 0\nc = 3\n"));   // code jamais touché
    }

    void origineSurUneLigne()
    {
        FakeAiServer server;
        AiClient client;
        AiReviewer reviewer(&client);
        EditorTab editor;
        editor.setText(QStringLiteral("a\nbcd\n"));
        editor.setSelection(1, 0, 1, 2);
        QSignalSpy started(&reviewer, &AiReviewer::started);
        QSignalSpy answered(&reviewer, &AiReviewer::answered);
        QVERIFY(reviewer.start(&editor, settingsFor(server), AiReviewer::Task::Explain));
        QCOMPARE(started.first().at(0).toString(), QStringLiteral("Explication"));
        QCOMPARE(started.first().at(1).toString(), QStringLiteral("sans titre, ligne 2"));
        QVERIFY(answered.wait(5000));
    }

    void erreurTransmise()
    {
        FakeAiServer server;
        server.status = 404;
        server.body = R"({"error":{"message":"model not found"}})";
        AiClient client;
        AiReviewer reviewer(&client);
        EditorTab editor;
        editor.setText(QStringLiteral("x"));
        editor.selectAll();
        QSignalSpy failed(&reviewer, &AiReviewer::failed);
        QVERIFY(reviewer.start(&editor, settingsFor(server), AiReviewer::Task::Explain));
        QVERIFY(failed.wait(5000));
        QVERIFY(failed.first().first().toString().contains("model not found"));
        QVERIFY(!reviewer.isBusy());
    }

    void refusAvantEnvoi()
    {
        AiClient client;
        AiReviewer reviewer(&client);
        QSignalSpy message(&reviewer, &AiReviewer::message);
        QSignalSpy started(&reviewer, &AiReviewer::started);
        EditorTab editor;
        editor.setText(QStringLiteral("x"));
        QVERIFY(!reviewer.start(&editor, AiSettings{}, AiReviewer::Task::Check));   // rien de sélectionné
        QVERIFY(message.last().first().toString().contains("sélectionner"));
        QSignalSpy failed(&reviewer, &AiReviewer::failed);
        editor.selectAll();
        QVERIFY(!reviewer.start(&editor, AiSettings{}, AiReviewer::Task::Check));   // non configurée
        QCOMPARE(failed.size(), 1);
        QCOMPARE(started.size(), 0);
        QVERIFY(!reviewer.isBusy());
    }

    void reponseDUneAutreCommandeIgnoree()
    {
        FakeAiServer server;
        AiClient client;
        AiReviewer reviewer(&client);
        QSignalSpy answered(&reviewer, &AiReviewer::answered);
        QSignalSpy done(&client, &AiClient::chatFinished);
        QVERIFY(client.chat(settingsFor(server), {}));   // requête d'« IA : commenter »
        QVERIFY(done.wait(5000));
        QCOMPARE(answered.size(), 0);
    }
};

QTEST_MAIN(TestAiReviewer)
#include "tst_aireviewer.moc"
