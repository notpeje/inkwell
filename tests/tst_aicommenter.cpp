// Tests d'AiCommenter : conversation envoyée, code extrait de la réponse, sélection
// remplacée en une action annulable, réponse écartée si le code a changé ou si l'onglet
// a été fermé.

#include "FakeAiServer.h"

#include "ai/AiClient.h"
#include "ai/AiCommenter.h"
#include "editor/EditorTab.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>

#include <memory>

namespace {

QByteArray replyWith(const QString &content)
{
    const QJsonObject message{{"role", "assistant"}, {"content", content}};
    const QJsonObject root{{"choices", QJsonArray{QJsonObject{{"message", message}}}}};
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

AiSettings settingsFor(const FakeAiServer &server)
{
    AiSettings s;
    s.url = server.url();
    s.model = QStringLiteral("modele-test");
    return s;
}

} // namespace

class TestAiCommenter : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void conversation()
    {
        const QJsonArray messages =
            AiCommenter::buildMessages(QStringLiteral("python"), {QStringLiteral("#"), {}, {}}, QStringLiteral("x = 1\n"));
        QCOMPARE(messages.size(), 2);
        QCOMPARE(messages[0].toObject().value("role").toString(), QStringLiteral("system"));
        QVERIFY(messages[0].toObject().value("content").toString().contains("commentaires"));
        const QString user = messages[1].toObject().value("content").toString();
        QCOMPARE(messages[1].toObject().value("role").toString(), QStringLiteral("user"));
        QVERIFY(user.contains("python"));
        QVERIFY(user.contains(QStringLiteral("« # »")));
        QVERIFY(user.endsWith("x = 1\n"));
        // Langage à commentaires de bloc seulement (HTML) ; texte brut : à déduire.
        const QString html = AiCommenter::buildMessages(QStringLiteral("html"), {{}, "<!--", "-->"}, "<p/>")
                                 .at(1).toObject().value("content").toString();
        QVERIFY(html.contains(QStringLiteral("« <!-- … --> »")));
        const QString plain = AiCommenter::buildMessages({}, {}, "x").at(1).toObject().value("content").toString();
        QVERIFY(plain.contains("déduire"));
        QVERIFY(!plain.contains("Commentaires"));
    }

    void extractionDuCode()
    {
        QCOMPARE(AiCommenter::extractCode("# a\nx = 1"), QStringLiteral("# a\nx = 1"));
        QCOMPARE(AiCommenter::extractCode("```python\n# a\nx = 1\n```"), QStringLiteral("# a\nx = 1"));
        QCOMPARE(AiCommenter::extractCode("Voici :\n```\nx = 1\n```\nVoilà."), QStringLiteral("x = 1"));
        QCOMPARE(AiCommenter::extractCode("a\r\nb\r\n"), QStringLiteral("a\nb\n"));
    }

    void ajustementALaSelection()
    {
        // Retour à la ligne final : comme l'original.
        QCOMPARE(AiCommenter::fitToSelection("# a\nx = 1\n", "x = 1", "\n"), QStringLiteral("# a\nx = 1"));
        QCOMPARE(AiCommenter::fitToSelection("# a\nx = 1", "x = 1\n", "\n"), QStringLiteral("# a\nx = 1\n"));
        // Fins de ligne du document.
        QCOMPARE(AiCommenter::fitToSelection("# a\nx = 1", "x = 1\r\n", "\r\n"), QStringLiteral("# a\r\nx = 1\r\n"));
    }

    void remplaceLaSelectionEnUneAction()
    {
        FakeAiServer server;
        server.body = replyWith(QStringLiteral("```python\n# Valeur de départ.\nx = 1\n```"));
        AiClient client;
        AiCommenter commenter(&client);
        EditorTab editor;
        editor.forceLanguage(QStringLiteral("python"));
        editor.setText(QStringLiteral("avant\nx = 1\naprès\n"));
        editor.setSelection(1, 0, 2, 0);   // « x = 1\n »
        QSignalSpy finished(&commenter, &AiCommenter::finished);
        QVERIFY(commenter.start(&editor, settingsFor(server)));
        QVERIFY(commenter.isBusy());
        QVERIFY(finished.wait(5000));
        QCOMPARE(editor.text(), QStringLiteral("avant\n# Valeur de départ.\nx = 1\naprès\n"));
        QCOMPARE(editor.selectedText(), QStringLiteral("# Valeur de départ.\nx = 1\n"));
        // Code envoyé : la sélection seule.
        const QJsonArray sent = QJsonDocument::fromJson(server.last().body).object().value("messages").toArray();
        const QString user = sent.at(1).toObject().value("content").toString();
        QVERIFY(user.endsWith("\n\nx = 1\n"));
        QVERIFY(user.contains(QStringLiteral("Langage : python")));
        QVERIFY(user.contains(QStringLiteral("« # »")));   // syntaxe de ctrl-/ pour ce langage
        editor.undo();
        QCOMPARE(editor.text(), QStringLiteral("avant\nx = 1\naprès\n"));
    }

    void codeModifiePendantLaRequete()
    {
        FakeAiServer server;
        server.body = replyWith(QStringLiteral("# c\nx = 1"));
        AiClient client;
        AiCommenter commenter(&client);
        EditorTab editor;
        editor.setText(QStringLiteral("x = 1\n"));
        editor.setSelection(0, 0, 0, 5);
        QSignalSpy finished(&commenter, &AiCommenter::finished);
        QSignalSpy message(&commenter, &AiCommenter::message);
        QVERIFY(commenter.start(&editor, settingsFor(server)));
        editor.setText(QStringLiteral("y = 2\n"));   // l'utilisateur continue d'écrire
        QVERIFY(finished.wait(5000));
        QCOMPARE(editor.text(), QStringLiteral("y = 2\n"));
        QVERIFY(message.last().first().toString().contains("changé"));
    }

    void ongletFermePendantLaRequete()
    {
        FakeAiServer server;
        AiClient client;
        AiCommenter commenter(&client);
        auto editor = std::make_unique<EditorTab>();
        editor->setText(QStringLiteral("x = 1"));
        editor->selectAll();
        QSignalSpy finished(&commenter, &AiCommenter::finished);
        QVERIFY(commenter.start(editor.get(), settingsFor(server)));
        editor.reset();
        QVERIFY(finished.wait(5000));
        QVERIFY(!commenter.isBusy());
    }

    void refusSansSelectionOuNonConfiguree()
    {
        AiClient client;
        AiCommenter commenter(&client);
        QSignalSpy message(&commenter, &AiCommenter::message);
        EditorTab editor;
        editor.setText(QStringLiteral("x = 1"));
        QVERIFY(!commenter.start(&editor, AiSettings{}));   // rien de sélectionné
        QVERIFY(message.last().first().toString().contains("sélectionner"));
        editor.selectAll();
        QVERIFY(!commenter.start(&editor, AiSettings{}));   // modèle vide
        QVERIFY(message.last().first().toString().contains("non configurée"));
        QVERIFY(!commenter.isBusy());
    }

    void erreurDuServeur()
    {
        FakeAiServer server;
        server.status = 500;
        server.body = R"({"error":{"message":"surcharge"}})";
        AiClient client;
        AiCommenter commenter(&client);
        EditorTab editor;
        editor.setText(QStringLiteral("x = 1"));
        editor.selectAll();
        QSignalSpy finished(&commenter, &AiCommenter::finished);
        QSignalSpy message(&commenter, &AiCommenter::message);
        QVERIFY(commenter.start(&editor, settingsFor(server)));
        QVERIFY(finished.wait(5000));
        QCOMPARE(editor.text(), QStringLiteral("x = 1"));
        QVERIFY(message.last().first().toString().contains("surcharge"));
    }
};

QTEST_MAIN(TestAiCommenter)
#include "tst_aicommenter.moc"
