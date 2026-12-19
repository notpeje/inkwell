// Tests d'AiNoteWriter (« IA : réécrire la note ») : consigne avec et sans modèle, note tirée
// de la réponse, garde-fou, proposition qui ne touche pas la note, acceptation en une action
// annulable, refus si la note a changé ou si l'onglet est fermé. Et le texte d'un modèle
// montré à l'IA (NoteTemplates::templateText). Et « IA : rédiger la fiche » (mode Draft) :
// consigne, garde-fou des mails et téléphones, modèle retrouvé par son dossier (forFolder).

#include "FakeAiServer.h"

#include "ai/AiClient.h"
#include "ai/AiNoteWriter.h"
#include "editor/EditorTab.h"
#include "notebook/NoteTemplates.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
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

QString systemOf(const QJsonArray &messages)
{
    return messages.at(0).toObject().value("content").toString();
}

QString userOf(const QJsonArray &messages)
{
    return messages.at(1).toObject().value("content").toString();
}

const QString Note = QStringLiteral("---\ntype: contact\nmail: paul@exemple.fr\n---\n\n# Paul\n\nrencontré a la conf [[Lyon]] #pro\n");
const QString Fixed = QStringLiteral("---\ntype: contact\ntéléphone:\nmail: paul@exemple.fr\n---\n\n# Paul\n\nRencontré à la conférence [[Lyon]] #pro.\n");

// Fiche Contact tout juste créée, un mail collé dedans.
const QString Pasted = QStringLiteral(
    "---\ntype: contact\ntéléphone:\nmail:\n---\n\n# Paul Martin\n\n"
    "Bonjour,\n\nSuite à notre échange au salon, je vous envoie le devis vendredi prochain.\n\n"
    "Bien cordialement,\nPaul Martin\nResponsable achats — Atelier Lumière\n"
    "Tél. : +33 (0)6 12 34 56 78\npaul.martin@atelier-lumiere.fr\n"
    "Ce message et ses pièces jointes sont confidentiels. Si vous n'en êtes pas le destinataire, "
    "merci de le détruire et d'en avertir l'expéditeur. Toute diffusion est interdite.\n");
const QString Drafted = QStringLiteral(
    "---\ntype: contact\ntéléphone: 06 12 34 56 78\nmail: paul.martin@atelier-lumiere.fr\n---\n\n"
    "# Paul Martin\n\nResponsable achats chez Atelier Lumière, rencontré au salon. Devis promis "
    "pour le 2026-12-25.\n");

} // namespace

class TestAiNoteWriter : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void conversationAvecModele()
    {
        const QJsonArray messages = AiNoteWriter::buildMessages(Note, QStringLiteral("---\ntype: contact\n---\n# {{titre}}\n"),
                                                                QStringLiteral("Paul.md"));
        QCOMPARE(messages.size(), 2);
        QCOMPARE(messages[0].toObject().value("role").toString(), QStringLiteral("system"));
        QVERIFY(systemOf(messages).contains("modèle"));
        QVERIFY(systemOf(messages).contains("N'invente rien"));
        const QString user = userOf(messages);
        QVERIFY(user.startsWith("Fichier : Paul.md"));
        QVERIFY(user.contains("=== MODÈLE ===\n---\ntype: contact\n---\n# {{titre}}\n"));
        QVERIFY(user.contains("=== NOTE ===\n" + Note));
        QVERIFY(user.indexOf("MODÈLE") < user.indexOf("=== NOTE"));
    }

    void conversationSansModele()
    {
        const QJsonArray messages = AiNoteWriter::buildMessages(Note, {}, QStringLiteral("Paul.md"));
        QVERIFY(!userOf(messages).contains("MODÈLE"));
        QVERIFY(systemOf(messages).contains("Mise en forme libre"));
        QVERIFY(!systemOf(messages).contains("{{curseur}}"));
    }

    void noteDeLaReponse()
    {
        QCOMPARE(AiNoteWriter::extractText("# A\r\ntexte\r\n"), QStringLiteral("# A\ntexte\n"));
        // Emballage retiré, annoncé comme Markdown ou sans autre bloc dedans.
        QCOMPARE(AiNoteWriter::extractText("```markdown\n# A\n\n```py\nx\n```\n```"), QStringLiteral("# A\n\n```py\nx\n```\n"));
        QCOMPARE(AiNoteWriter::extractText("```\n# A\ntexte\n```\n"), QStringLiteral("# A\ntexte\n"));
        // Note qui commence et finit par du code : gardée telle quelle.
        const QString code = QStringLiteral("```py\nx\n```\ntexte\n```sh\nls\n```");
        QCOMPARE(AiNoteWriter::extractText(code), code);
        const QString bare = QStringLiteral("```\nx\n```\ntexte\n```\nls\n```");
        QCOMPARE(AiNoteWriter::extractText(bare), bare);
    }

    void gardeFou_data()
    {
        QTest::addColumn<QString>("original");
        QTest::addColumn<QString>("proposal");
        QTest::addColumn<QString>("refus");   // vide : acceptée
        QTest::newRow("correcte") << Note << Fixed << QString();
        QTest::newRow("vide") << Note << QStringLiteral("  \n") << QStringLiteral("vide");
        QTest::newRow("propriété") << Note << QString(Fixed).replace("paul@exemple.fr", "") << QStringLiteral("mail");
        QTest::newRow("propriété changée") << Note << QString(Fixed).replace("paul@", "pol@") << QStringLiteral("mail");
        QTest::newRow("lien") << Note << QString(Fixed).replace("[[Lyon]]", "Lyon") << QStringLiteral("[[Lyon]]");
        QTest::newRow("dessin") << QStringLiteral("a ![[c.excalidraw]]\n") << QStringLiteral("a\n") << QStringLiteral("c.excalidraw");
        QTest::newRow("tag") << Note << QString(Fixed).replace("#pro", "pro") << QStringLiteral("#pro");
        QTest::newRow("adresse") << QStringLiteral("voir https://exemple.fr/a?b=1.\n") << QStringLiteral("voir le site.\n")
                                 << QStringLiteral("https://exemple.fr/a?b=1");
        QTest::newRow("case cochée") << QStringLiteral("- [x] fait\n- [ ] reste\n") << QStringLiteral("- [ ] fait\n- [ ] reste\n")
                                     << QStringLiteral("case");
        QTest::newRow("case retirée") << QStringLiteral("- [ ] un\n- [ ] deux\n") << QStringLiteral("- [ ] un et deux\n")
                                      << QStringLiteral("case");
        // Case vide du modèle ajoutée : permise.
        QTest::newRow("case du modèle") << QStringLiteral("- [x] fait\n") << QStringLiteral("## À faire\n\n- [ ]\n- [x] fait\n")
                                        << QString();
        const QString longNote = QString(QStringLiteral("Une phrase assez longue pour compter. ")).repeated(10);
        QTest::newRow("résumée") << longNote << QStringLiteral("Un résumé.") << QStringLiteral("moitié");
    }

    void gardeFou()
    {
        QFETCH(QString, original);
        QFETCH(QString, proposal);
        QFETCH(QString, refus);
        const QString error = AiNoteWriter::check(original, proposal);
        if (refus.isEmpty())
            QVERIFY2(error.isEmpty(), qPrintable(error));
        else
            QVERIFY2(error.contains(refus), qPrintable(error));
    }

    void propositionPuisAcceptation()
    {
        FakeAiServer server;
        server.body = replyWith("```markdown\n" + Fixed + "```");
        AiClient client;
        AiNoteWriter writer(&client);
        EditorTab editor;
        editor.setText(Note);
        editor.SendScintilla(QsciScintilla::SCI_EMPTYUNDOBUFFER);
        QSignalSpy proposed(&writer, &AiNoteWriter::proposed);
        QVERIFY(writer.start(&editor, settingsFor(server), QStringLiteral("---\ntype: contact\n---\n")));
        QVERIFY(writer.isBusy());
        QVERIFY(!writer.start(&editor, settingsFor(server), {}));   // une à la fois
        QVERIFY(proposed.wait(5000));
        QCOMPARE(proposed.first().at(0).toString(), Note);
        QCOMPARE(proposed.first().at(1).toString(), Fixed);
        QCOMPARE(editor.text(), Note);   // rien sans validation
        QVERIFY(writer.hasProposal());
        // Note entière et modèle envoyés.
        const QJsonArray sent = QJsonDocument::fromJson(server.last().body).object().value("messages").toArray();
        QVERIFY(userOf(sent).contains("=== NOTE ===\n" + Note));
        QVERIFY(userOf(sent).contains("=== MODÈLE ==="));

        QVERIFY(writer.accept());
        QCOMPARE(editor.text(), Fixed);
        QVERIFY(!writer.hasProposal());
        editor.undo();   // une seule action
        QCOMPARE(editor.text(), Note);
    }

    void finsDeLigneDuDocument()
    {
        FakeAiServer server;
        server.body = replyWith(QStringLiteral("# A\n\nTexte corrigé.\n"));
        AiClient client;
        AiNoteWriter writer(&client);
        EditorTab editor;
        editor.setEolMode(QsciScintilla::EolWindows);
        editor.setText(QStringLiteral("# A\r\n\r\ntexte corige\r\n"));
        QSignalSpy proposed(&writer, &AiNoteWriter::proposed);
        QVERIFY(writer.start(&editor, settingsFor(server), {}));
        QVERIFY(proposed.wait(5000));
        QCOMPARE(writer.original(), QStringLiteral("# A\n\ntexte corige\n"));
        QVERIFY(writer.accept());
        QCOMPARE(editor.text(), QStringLiteral("# A\r\n\r\nTexte corrigé.\r\n"));
    }

    void refus()
    {
        FakeAiServer server;
        server.body = replyWith(QString(Fixed).replace("[[Lyon]]", "Lyon"));
        AiClient client;
        AiNoteWriter writer(&client);
        EditorTab editor;
        editor.setText(Note);
        QSignalSpy failed(&writer, &AiNoteWriter::failed);
        QSignalSpy proposed(&writer, &AiNoteWriter::proposed);
        QVERIFY(writer.start(&editor, settingsFor(server), {}));
        QVERIFY(failed.wait(5000));
        QVERIFY(failed.first().first().toString().contains("[[Lyon]]"));
        QCOMPARE(proposed.count(), 0);
        QVERIFY(!writer.hasProposal());
        QCOMPARE(editor.text(), Note);
    }

    void rienAChanger()
    {
        FakeAiServer server;
        server.body = replyWith(Note);
        AiClient client;
        AiNoteWriter writer(&client);
        EditorTab editor;
        editor.setText(Note);
        QSignalSpy failed(&writer, &AiNoteWriter::failed);
        QVERIFY(writer.start(&editor, settingsFor(server), {}));
        QVERIFY(failed.wait(5000));
        QVERIFY(failed.first().first().toString().contains("rien à changer"));
    }

    void noteModifiee()
    {
        FakeAiServer server;
        server.body = replyWith(Fixed);
        AiClient client;
        AiNoteWriter writer(&client);
        EditorTab editor;
        editor.setText(Note);
        QSignalSpy proposed(&writer, &AiNoteWriter::proposed);
        QSignalSpy message(&writer, &AiNoteWriter::message);
        QVERIFY(writer.start(&editor, settingsFor(server), {}));
        QVERIFY(proposed.wait(5000));
        editor.append(QStringLiteral("ajout\n"));   // l'utilisateur continue d'écrire
        QVERIFY(!writer.isCurrent());
        QVERIFY(!writer.accept());
        QCOMPARE(editor.text(), Note + "ajout\n");
        QVERIFY(message.last().first().toString().contains("changé"));
        QVERIFY(!writer.hasProposal());
    }

    void noteModifieePendantLaRequete()
    {
        FakeAiServer server;
        server.body = replyWith(Fixed);
        AiClient client;
        AiNoteWriter writer(&client);
        EditorTab editor;
        editor.setText(Note);
        QSignalSpy failed(&writer, &AiNoteWriter::failed);
        QVERIFY(writer.start(&editor, settingsFor(server), {}));
        editor.append(QStringLiteral("ajout\n"));
        QVERIFY(failed.wait(5000));
        QVERIFY(failed.first().first().toString().contains("changé"));
        QVERIFY(!writer.hasProposal());
    }

    void ongletFerme()
    {
        FakeAiServer server;
        server.body = replyWith(Fixed);
        AiClient client;
        AiNoteWriter writer(&client);
        auto editor = std::make_unique<EditorTab>();
        editor->setText(Note);
        QSignalSpy proposed(&writer, &AiNoteWriter::proposed);
        QVERIFY(writer.start(editor.get(), settingsFor(server), {}));
        QVERIFY(proposed.wait(5000));
        editor.reset();
        QVERIFY(!writer.accept());
        QVERIFY(!writer.hasProposal());
    }

    void annuleeEnAttente()
    {
        FakeAiServer server;
        server.silent = true;
        AiClient client;
        AiNoteWriter writer(&client);
        EditorTab editor;
        editor.setText(Note);
        QVERIFY(writer.start(&editor, settingsFor(server), {}));
        QVERIFY(client.isBusy());
        writer.reject();
        QVERIFY(!writer.isBusy());
        QVERIFY(!client.isBusy());
        QVERIFY(writer.start(&editor, settingsFor(server), {}));   // de nouveau possible
    }

    void refusAvantEnvoi()
    {
        AiClient client;
        AiNoteWriter writer(&client);
        QSignalSpy message(&writer, &AiNoteWriter::message);
        EditorTab editor;
        editor.setText(QStringLiteral("  \n"));
        QVERIFY(!writer.start(&editor, AiSettings{}, {}));
        QVERIFY(message.last().first().toString().contains("vide"));
        editor.setText(QString(AiNoteWriter::MaxSize + 1, QLatin1Char('a')));
        QVERIFY(!writer.start(&editor, AiSettings{}, {}));
        QVERIFY(message.last().first().toString().contains("trop longue"));
        editor.setText(Note);
        QVERIFY(!writer.start(&editor, AiSettings{}, {}));   // modèle vide
        QVERIFY(message.last().first().toString().contains("non configurée"));
        QVERIFY(!writer.isBusy());
    }

    void conversationRedaction()
    {
        const QJsonArray messages = AiNoteWriter::buildMessages(
            Pasted, QStringLiteral("---\ntype: contact\ntéléphone:\n---\n# {{titre}}\n"), QStringLiteral("Paul Martin.md"),
            AiNoteWriter::Mode::Draft, QDate(2026, 12, 18));
        QCOMPARE(messages.size(), 2);
        const QString system = systemOf(messages);
        QVERIFY(system.contains("fiche"));
        QVERIFY(system.contains("n'invente rien"));
        QVERIFY(system.contains("AAAA-MM-JJ"));
        QVERIFY(system.contains("{{curseur}}"));
        const QString user = userOf(messages);
        QVERIFY(user.startsWith("Fichier : Paul Martin.md\nDate du jour : 2026-12-18\n"));
        QVERIFY(user.contains("=== MODÈLE ===\n---\ntype: contact\ntéléphone:\n---\n# {{titre}}\n"));
        QVERIFY(user.contains("=== NOTE ===\n" + Pasted));
        // La réécriture garde sa consigne.
        QVERIFY(!systemOf(AiNoteWriter::buildMessages(Note, {}, QStringLiteral("Paul.md"))).contains("texte brut"));
    }

    void gardeFouRedaction_data()
    {
        QTest::addColumn<QString>("original");
        QTest::addColumn<QString>("proposal");
        QTest::addColumn<QString>("refus");   // vide : acceptée
        // Signature et mentions légales retirées : bien plus courte, mais acceptée.
        QTest::newRow("correcte") << Pasted << Drafted << QString();
        QTest::newRow("mail perdu") << Pasted << QString(Drafted).replace("paul.martin@atelier-lumiere.fr", "")
                                    << QStringLiteral("paul.martin@atelier-lumiere.fr");
        // Une adresse perdue n'est pas retrouvée dans une autre plus longue qui la contient.
        QTest::newRow("mail dans un autre") << QStringLiteral("jo@atelier.fr, bijo@atelier.fr\n")
                                            << QStringLiteral("mail : bijo@atelier.fr\n") << QStringLiteral("jo@atelier.fr");
        QTest::newRow("mail en majuscules") << Pasted << QString(Drafted).replace("paul.martin", "Paul.Martin") << QString();
        QTest::newRow("téléphone perdu") << Pasted << QString(Drafted).replace("06 12 34 56 78", "")
                                         << QStringLiteral("5678");
        QTest::newRow("téléphone changé") << Pasted << QString(Drafted).replace("06 12 34 56 78", "06 12 34 56 79")
                                          << QStringLiteral("téléphone");
        QTest::newRow("téléphone international") << Pasted << QString(Drafted).replace("06 12 34 56 78", "+33612345678")
                                                 << QString();
        // Une date n'est pas un numéro.
        QTest::newRow("date") << QStringLiteral("Rendez-vous le 2026-12-18 14:30, 20261218 1430.\n")
                              << QStringLiteral("Rendez-vous.\n") << QString();
        // Dates à la suite, ou date et heure à points, remises en AAAA-MM-JJ comme le demande
        // la consigne : ce ne sont pas des numéros.
        QTest::newRow("dates à la suite") << QStringLiteral("Réunions : 2026-12-05 2026-12-12\n")
                                          << QStringLiteral("Réunions le 2026-12-05 et le 2026-12-12.\n") << QString();
        QTest::newRow("date à points") << QStringLiteral("RDV le 05.12.2026 14.30\n")
                                       << QStringLiteral("RDV le 2026-12-05 à 14:30.\n") << QString();
        // Fixe et portable sur une ligne de signature, rangés chacun dans sa propriété.
        QTest::newRow("deux numéros à la suite")
            << QStringLiteral("Tél. 01 23 45 67 89  06 12 34 56 78\n")
            << QStringLiteral("fixe : 01 23 45 67 89\nportable : 06 12 34 56 78\n") << QString();
        QTest::newRow("deux numéros, un perdu")
            << QStringLiteral("Tél. 01 23 45 67 89 06.12.34.56.78\n")
            << QStringLiteral("fixe : 01 23 45 67 89\n") << QStringLiteral("5678");
        // Contrôles communs : valeur remplie, lien, case.
        QTest::newRow("type changé") << Pasted << QString(Drafted).replace("type: contact", "type: personne")
                                     << QStringLiteral("type");
        QTest::newRow("lien") << QStringLiteral("vu avec [[Lyon]]\n") << QStringLiteral("vu\n") << QStringLiteral("[[Lyon]]");
        QTest::newRow("case") << QStringLiteral("- [x] devis\n") << QStringLiteral("devis\n") << QStringLiteral("case");
    }

    void gardeFouRedaction()
    {
        QFETCH(QString, original);
        QFETCH(QString, proposal);
        QFETCH(QString, refus);
        const QString error = AiNoteWriter::check(original, proposal, AiNoteWriter::Mode::Draft);
        if (refus.isEmpty())
            QVERIFY2(error.isEmpty(), qPrintable(error));
        else
            QVERIFY2(error.contains(refus), qPrintable(error));
        // En réécriture, la même réponse serait refusée comme résumée.
        if (QTest::currentDataTag() == QByteArray("correcte"))
            QVERIFY(AiNoteWriter::check(original, proposal).contains("moitié"));
    }

    void redactionAcceptee()
    {
        FakeAiServer server;
        server.body = replyWith(Drafted);
        AiClient client;
        AiNoteWriter writer(&client);
        EditorTab editor;
        editor.setText(Pasted);
        QSignalSpy proposed(&writer, &AiNoteWriter::proposed);
        QSignalSpy message(&writer, &AiNoteWriter::message);
        QVERIFY(writer.start(&editor, settingsFor(server), QStringLiteral("---\ntype: contact\n---\n"),
                             AiNoteWriter::Mode::Draft));
        QCOMPARE(writer.mode(), AiNoteWriter::Mode::Draft);
        QVERIFY(message.last().first().toString().contains("rédaction en cours"));
        QVERIFY(proposed.wait(5000));
        QVERIFY(server.last().body.contains("Date du jour"));
        QVERIFY(message.last().first().toString().contains("rédaction proposée"));
        QCOMPARE(editor.text(), Pasted);   // rien sans validation
        QVERIFY(writer.accept());
        QCOMPARE(editor.text(), Drafted);
        QVERIFY(message.last().first().toString().contains("fiche rédigée"));
        editor.undo();
        QCOMPARE(editor.text(), Pasted);
    }

    void modeleDuDossier()
    {
        QTemporaryDir dir;
        NoteTemplates templates(dir.path());
        templates.installDefaults(QDir(dir.path()).filePath(QStringLiteral(".inkwell/modeles")));
        QCOMPARE(templates.forFolder(QStringLiteral("Contacts")), QStringLiteral("Contact"));
        QCOMPARE(templates.forFolder(QStringLiteral("projets/")), QStringLiteral("Projet"));
        QVERIFY(templates.forFolder(QStringLiteral("Contacts/Amis")).isEmpty());
        QVERIFY(templates.forFolder(QStringLiteral("Divers")).isEmpty());
        QVERIFY(templates.forFolder(QStringLiteral(".")).isEmpty());
        QVERIFY(templates.forFolder({}).isEmpty());
    }

    void texteDuModele()
    {
        QTemporaryDir dir;
        NoteTemplates templates(dir.path());
        templates.installDefaults(QDir(dir.path()).filePath(QStringLiteral(".inkwell/modeles")));
        const NoteTemplates::Type type = templates.forType(QStringLiteral("contact"));
        QCOMPARE(type.name, QStringLiteral("Contact"));
        const QString text = templates.templateText(type.name);
        QVERIFY(text.startsWith("---\ntype: contact\n"));
        QVERIFY(!text.contains("dossier:"));
        QVERIFY(text.contains("{{titre}}"));   // non remplacés
        QVERIFY(templates.templateText({}).isEmpty());
        QVERIFY(templates.templateText(QStringLiteral("Absent")).isEmpty());
    }
};

QTEST_MAIN(TestAiNoteWriter)
#include "tst_ainotewriter.moc"
