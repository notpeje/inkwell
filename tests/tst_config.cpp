// Tests de Config : défauts, lecture, JSON invalide toléré, clés invalides.

#include "config/Config.h"
#include "config/ConfigTemplate.h"
#include "config/JsonText.h"
#include "editor/ThemeCatalog.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

} // namespace

class TestConfig : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void fichierAbsentDonneLesDefauts()
    {
        QTemporaryDir tmp;
        Config config(tmp.filePath(QStringLiteral("absent.json")));
        QSignalSpy spy(&config, &Config::changed);
        QVERIFY(config.load());
        QCOMPARE(spy.count(), 1);
        QVERIFY(config.lastError().isEmpty());
        QVERIFY(config.warnings().isEmpty());
        QCOMPARE(config.editor(), EditorSettings());
        QCOMPARE(config.themeName(), QStringLiteral("minuit"));
        QVERIFY(config.keymap().isEmpty());
    }

    void fichierParDefautRedonneLesDefauts()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("sous/dossier/config.json"));
        Config config(path);
        QVERIFY(config.ensureFileExists());
        QVERIFY(QFile::exists(path));
        QVERIFY(config.load());
        QVERIFY2(config.warnings().isEmpty(), qPrintable(config.warnings().join('\n')));
        QCOMPARE(config.editor(), EditorSettings());
        QCOMPARE(config.terminal(), TerminalSettings());
    }

    void ensureFileExistsNEcrasePas()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, R"({"theme": "light"})");
        Config config(path);
        QVERIFY(config.ensureFileExists());
        QVERIFY(config.load());
        QCOMPARE(config.themeName(), QStringLiteral("light"));
    }

    void litLesValeurs()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, R"({
            "theme": "light",
            "editor": {"fontFamily": "DejaVu Sans Mono", "fontSize": 14, "tabWidth": 2,
                       "softTabs": false, "showLineNumbers": false, "wordWrap": true,
                       "autocomplete": false, "autocompleteMinLength": 2, "inconnue": 3},
            "keymap": {"core:save": "ctrl-s"}
        })");
        Config config(path);
        QVERIFY(config.load());
        QVERIFY(config.warnings().isEmpty());
        QCOMPARE(config.themeName(), QStringLiteral("light"));
        QCOMPARE(config.editor().fontFamily, QStringLiteral("DejaVu Sans Mono"));
        QCOMPARE(config.editor().fontSize, 14);
        QCOMPARE(config.editor().tabWidth, 2);
        QCOMPARE(config.editor().softTabs, false);
        QCOMPARE(config.editor().showLineNumbers, false);
        QCOMPARE(config.editor().wordWrap, true);
        QCOMPARE(config.editor().autocomplete, false);
        QCOMPARE(config.editor().autocompleteMinLength, 2);
        QCOMPARE(config.editor().folding, true);   // clé absente : défaut
        QCOMPARE(config.keymap().value(QStringLiteral("core:save")).toString(),
                 QStringLiteral("ctrl-s"));
    }

    void litLaSectionAi()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        // Chaîne ordinaire : moc lit mal les « // » d'une chaîne brute.
        writeFile(path, "{\"ai\": {\"url\": \" http://localhost:11434/v1/ \", \"model\": \"qwen2.5-coder\","
                        " \"apiKey\": \"sk-test\"}}");
        Config config(path);
        QVERIFY(config.load());
        QVERIFY(config.warnings().isEmpty());
        QCOMPARE(config.ai().url, QStringLiteral("http://localhost:11434/v1"));   // slash final retiré
        QCOMPARE(config.ai().model, QStringLiteral("qwen2.5-coder"));
        QCOMPARE(config.ai().apiKey, QStringLiteral("sk-test"));
        QVERIFY(config.ai().isConfigured());
    }

    void sectionAiParDefautEtInvalide()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, ConfigTemplate::full());
        Config config(path);
        QVERIFY(config.load());
        QCOMPARE(config.ai(), AiSettings{});
        QVERIFY(!config.ai().isConfigured());   // modèle vide : IA désactivée

        writeFile(path, R"({"ai": {"model": 4, "apiKey": "k"}})");
        QVERIFY(config.load());
        QCOMPARE(config.warnings().size(), 1);
        QVERIFY(config.ai().model.isEmpty());
        QCOMPARE(config.ai().apiKey, QStringLiteral("k"));

        writeFile(path, R"({"ai": "gpt"})");
        QVERIFY(config.load());
        QCOMPARE(config.warnings().size(), 1);
        QCOMPARE(config.ai(), AiSettings{});
    }

    void fichierCreeLisibleParLUtilisateurSeul()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        Config config(path);
        QVERIFY(config.ensureFileExists());
        // Il peut recevoir une clé d'API.
        QVERIFY(!(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther)));
    }

    // Section « mail » des versions 0.1.4 et 0.2.0 : ignorée sans avertissement.
    void ancienneSectionMailIgnoree()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, R"({"theme": "nord", "mail": {"host": "imap.example.org"}})");
        Config config(path);
        QVERIFY(config.load());
        QVERIFY(config.warnings().isEmpty());
        QCOMPARE(config.themeName(), QStringLiteral("nord"));
    }

    void jsonInvalideGardeLesValeursPrecedentes()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, R"({"editor": {"tabWidth": 8}})");
        Config config(path);
        QVERIFY(config.load());
        QCOMPARE(config.editor().tabWidth, 8);

        QSignalSpy spy(&config, &Config::changed);
        writeFile(path, R"({"editor": {"tabWidth": 2,}})");   // virgule en trop
        QVERIFY(!config.load());
        QVERIFY(!config.lastError().isEmpty());
        QCOMPARE(spy.count(), 0);
        QCOMPARE(config.editor().tabWidth, 8);

        // Une fois corrigé, l'erreur disparaît.
        writeFile(path, R"({"editor": {"tabWidth": 2}})");
        QVERIFY(config.load());
        QVERIFY(config.lastError().isEmpty());
        QCOMPARE(config.editor().tabWidth, 2);
    }

    void jsonInvalideAuDemarrageDonneLesDefauts()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, "pas du json");
        Config config(path);
        QVERIFY(!config.load());
        QCOMPARE(config.editor(), EditorSettings());
        QCOMPARE(config.themeName(), QStringLiteral("minuit"));
    }

    void racineQuiNEstPasUnObjet()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, "[1, 2]");
        Config config(path);
        QVERIFY(!config.load());
        QVERIFY(!config.lastError().isEmpty());
    }

    void valeursInvalidesRemplaceesParLeDefaut()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, R"({
            "theme": "violet",
            "editor": {"fontSize": 500, "tabWidth": 2.5, "softTabs": "oui",
                       "fontFamily": 12, "folding": false},
            "keymap": []
        })");
        Config config(path);
        QVERIFY(config.load());
        QCOMPARE(config.warnings().size(), 6);
        const EditorSettings defaults;
        QCOMPARE(config.themeName(), QStringLiteral("minuit"));
        QCOMPARE(config.editor().fontSize, defaults.fontSize);
        QCOMPARE(config.editor().tabWidth, defaults.tabWidth);
        QCOMPARE(config.editor().softTabs, defaults.softTabs);
        QCOMPARE(config.editor().fontFamily, defaults.fontFamily);
        QCOMPARE(config.editor().folding, false);   // la clé valide est prise
    }

    void entierHorsDesBornesDUnInt()
    {
        // Bornes testées avant toute conversion : 1e10 ne tient pas dans un int.
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, R"({"editor": {"fontSize": 1e10, "tabWidth": -1e10}})");
        Config config(path);
        QVERIFY(config.load());
        QCOMPARE(config.warnings().size(), 2);
        const EditorSettings defaults;
        QCOMPARE(config.editor().fontSize, defaults.fontSize);
        QCOMPARE(config.editor().tabWidth, defaults.tabWidth);
    }

    void cleRetireeRevientAuDefaut()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, R"({"editor": {"wordWrap": true}})");
        Config config(path);
        QVERIFY(config.load());
        QVERIFY(config.editor().wordWrap);
        writeFile(path, R"({})");
        QVERIFY(config.load());
        QVERIFY(!config.editor().wordWrap);
    }

    void commentairesAcceptes()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, "// en-tête\n{\n  /* bloc\n  sur deux lignes */\n"
                        "  \"theme\": \"light\", // fin de ligne\n"
                        "  \"editor\": {\"fontFamily\": \"a//b /* pas un commentaire */\"}\n}\n");
        Config config(path);
        QVERIFY2(config.load(), qPrintable(config.lastError()));
        QCOMPARE(config.themeName(), QStringLiteral("light"));
        QCOMPARE(config.editor().fontFamily, QStringLiteral("a//b /* pas un commentaire */"));
    }

    void stripCommentsGardeLesPositions()
    {
        const QByteArray in = "{\"a\": \"x\\\"//y\", // c\n\"b\": 1 /* d */}";
        const QByteArray out = JsonText::stripComments(in);
        QCOMPARE(out.size(), in.size());
        QCOMPARE(out, QByteArray("{\"a\": \"x\\\"//y\",     \n\"b\": 1        }"));
    }

    void tousLesThemesAcceptes()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        for (const QString &id : ThemeCatalog::ids()) {
            writeFile(path, QStringLiteral(R"({"theme": "%1"})").arg(id).toUtf8());
            Config config(path);
            QVERIFY(config.load());
            QVERIFY2(config.warnings().isEmpty(), qPrintable(config.warnings().join(';')));
            QCOMPARE(config.themeName(), id);
        }
        // Inconnu : avertissement qui le nomme, thème par défaut.
        writeFile(path, R"({"theme": "Dracula"})");
        Config config(path);
        QVERIFY(config.load());
        QCOMPARE(config.warnings().size(), 1);
        QVERIFY(config.warnings().first().contains(QLatin1String("Dracula")));
        QCOMPARE(config.themeName(), QStringLiteral("minuit"));
    }

    void changeLeTheme_data()
    {
        QTest::addColumn<QByteArray>("before");
        QTest::addColumn<QByteArray>("after");
        QTest::newRow("commentaires gardés")
            << QByteArray("// \"theme\": \"x\"\n{\n  // \"theme\": \"y\"\n  \"theme\" : \"nord\", // ici\n  \"editor\": {\"tabWidth\": 2}\n}\n")
            << QByteArray("// \"theme\": \"x\"\n{\n  // \"theme\": \"y\"\n  \"theme\" : \"vice\", // ici\n  \"editor\": {\"tabWidth\": 2}\n}\n");
        QTest::newRow("clé imbriquée ou en valeur")
            << QByteArray("{\"editor\": {\"theme\": \"a\"}, \"x\": [\"theme\", {\"theme\": 1}], \"y\": \"theme\", \"theme\": \"nord\"}")
            << QByteArray("{\"editor\": {\"theme\": \"a\"}, \"x\": [\"theme\", {\"theme\": 1}], \"y\": \"theme\", \"theme\": \"vice\"}");
        QTest::newRow("clé répétée") << QByteArray("{\"theme\": \"dark\", \"theme\": \"nord\"}")
                                     << QByteArray("{\"theme\": \"dark\", \"theme\": \"vice\"}");
        QTest::newRow("mauvais type") << QByteArray("{\"theme\": 12, \"a\": 1}") << QByteArray("{\"theme\": \"vice\", \"a\": 1}");
        QTest::newRow("échappement") << QByteArray("{\"a\": \"\\\\\\\"}\", \"theme\": \"no\\\"rd\"}")
                                     << QByteArray("{\"a\": \"\\\\\\\"}\", \"theme\": \"vice\"}");
        QTest::newRow("absente") << QByteArray("// {\n{\n  \"a\": 1\n}\n")
                                 << QByteArray("// {\n{\n  \"theme\": \"vice\",\n  \"a\": 1\n}\n");
        QTest::newRow("objet vide") << QByteArray("{}") << QByteArray("{\n  \"theme\": \"vice\"\n}");
        // Rien d'écrit : erreur de JSON, ou valeur à reprendre à la main.
        QTest::newRow("invalide") << QByteArray("{\"theme\": \"nord\",}") << QByteArray("{\"theme\": \"nord\",}");
        QTest::newRow("objet") << QByteArray("{\"theme\": {\"a\": 1}}") << QByteArray("{\"theme\": {\"a\": 1}}");
    }
    void changeLeTheme()
    {
        QFETCH(QByteArray, before);
        QFETCH(QByteArray, after);
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, before);
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner));
        Config config(path);
        QString error;
        const bool changed = config.writeTheme(QStringLiteral("vice"), &error);
        QCOMPARE(changed, before != after);
        QCOMPARE(error.isEmpty(), changed);
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), after);
        // Le fichier peut contenir une clé d'API : droits gardés.
        QVERIFY(!(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther)));
        if (changed) {
            QVERIFY(config.load());
            QCOMPARE(config.themeName(), QStringLiteral("vice"));
        }
    }

    void ecritLeDossierDuCahier_data()
    {
        QTest::addColumn<QByteArray>("before");
        QTest::addColumn<QByteArray>("after");
        QTest::newRow("section absente")
            << QByteArray("{\n  // à moi\n  \"theme\": \"nord\"\n}\n")
            << QByteArray("{\n  \"notebook\": {\n    \"path\": \"/c \\\"1\\\"\"\n  },\n  // à moi\n  \"theme\": \"nord\"\n}\n");
        QTest::newRow("clé absente")
            << QByteArray("{\"path\": \"non\", \"notebook\": { \"theme\": \"nord\" }}")
            << QByteArray("{\"path\": \"non\", \"notebook\": {\n    \"path\": \"/c \\\"1\\\"\", \"theme\": \"nord\" }}");
        QTest::newRow("remplacée")
            << QByteArray("{\"a\": {\"path\": 1}, \"notebook\": {\"path\": \"\" /* ici */}, \"b\": [2]}")
            << QByteArray("{\"a\": {\"path\": 1}, \"notebook\": {\"path\": \"/c \\\"1\\\"\" /* ici */}, \"b\": [2]}");
        QTest::newRow("section d'un autre type")
            << QByteArray("{\"notebook\": \"x\"}") << QByteArray("{\"notebook\": \"x\"}");
    }
    void ecritLeDossierDuCahier()
    {
        QFETCH(QByteArray, before);
        QFETCH(QByteArray, after);
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, before);
        Config config(path);
        QCOMPARE(config.writeNotebookPath(QStringLiteral("/c \"1\"")), before != after);
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), after);
    }

    void changeLeThemeSansFichierOuParLien()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        Config config(path);
        QVERIFY(!config.writeTheme(QStringLiteral("violet")));
        QVERIFY(!QFile::exists(path));
        QVERIFY(config.writeTheme(QStringLiteral("papier")));   // créé, avec ses commentaires
        QVERIFY(config.load());
        QCOMPARE(config.themeName(), QStringLiteral("papier"));

        // Lien symbolique (dotfiles) : la cible change, le lien reste.
        const QString link = tmp.filePath(QStringLiteral("lien.json"));
        QVERIFY(QFile::link(path, link));
        Config linked(link);
        QVERIFY(linked.writeTheme(QStringLiteral("nord")));
        QVERIFY(QFileInfo(link).isSymLink());
        QVERIFY(config.load());
        QCOMPARE(config.themeName(), QStringLiteral("nord"));
    }

    void agentsOpencode()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("config.json");
        writeFile(path, "{ // à moi\n \"opencode\": { \"program\": \"/x/opencode\", \"folders\": {"
                        "\"audit\": [\"~/a\", \"~/a\", \"/b\", 3], \"vide\": [] } } }");
        Config config(path);
        QVERIFY(config.load());
        QCOMPARE(config.agents().program, QStringLiteral("/x/opencode"));
        QCOMPARE(config.agents().folders.value(QStringLiteral("audit")), (QStringList{"~/a", "/b"}));
        QCOMPARE(config.warnings().size(), 1);

        const QMap<QString, QStringList> folders = {{QStringLiteral("équipe/\"relecteur\""), {QStringLiteral("~/é \\ b")}}};
        QString error;
        QVERIFY2(config.writeAgentFolders(folders, &error), qPrintable(error));
        QVERIFY(config.load());
        QCOMPARE(config.agents().folders, folders);
        QCOMPARE(config.agents().program, QStringLiteral("/x/opencode"));
        QVERIFY(config.warnings().isEmpty());
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.readAll().contains("// à moi"));

        // Section absente, puis valeur d'un autre genre : jamais écrasée.
        writeFile(path, "{}");
        QVERIFY(config.writeAgentFolders(folders));
        QVERIFY(config.load());
        QCOMPARE(config.agents().folders, folders);
        QVERIFY(config.writeAgentFolders({}));
        QVERIFY(config.load());
        QVERIFY(config.agents().folders.isEmpty());
        writeFile(path, "{ \"opencode\": { \"folders\": \"~/a\" } }");
        QVERIFY(!config.writeAgentFolders(folders));
    }

    void couleursDOrigine()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("config.json");
        // Fichier absent, sans ces clés, ou créé par Inkwell : les mêmes couleurs.
        for (const QByteArray &content : {QByteArray(), QByteArray("{}"), ConfigTemplate::full()}) {
            if (!content.isEmpty())
                writeFile(path, content);
            Config config(path);
            QVERIFY(config.load());
            QVERIFY(config.warnings().isEmpty());
            QCOMPARE(config.themeName(), QStringLiteral("minuit"));
            QCOMPARE(config.appColor(AppColor::App::Notebook), QStringLiteral("chocolat"));
            QCOMPARE(config.appColor(AppColor::App::Agents), QStringLiteral("sous-bois"));
        }
        // Les anciennes couleurs, écrites, sont un choix : gardées.
        writeFile(path, R"({"theme": "encre", "notebook": {"theme": "cahier"}, "opencode": {"theme": "agents"}})");
        Config config(path);
        QVERIFY(config.load());
        QVERIFY(config.warnings().isEmpty());
        QCOMPARE(config.themeName(), QStringLiteral("encre"));
        QCOMPARE(config.appColor(AppColor::App::Notebook), QStringLiteral("cahier"));
        QCOMPARE(config.appColor(AppColor::App::Agents), QStringLiteral("agents"));
    }

    void couleurDesApplis()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("config.json");
        writeFile(path, "{ \"theme\": \"#123456\", \"opencode\": { \"theme\": \"#14382F\" }, \"notebook\": { \"theme\": \"bleu\" } }");
        Config config(path);
        QVERIFY(config.load());
        QCOMPARE(config.themeName(), QStringLiteral("minuit"));   // le code veut un vrai thème
        QCOMPARE(config.appColor(AppColor::App::Agents), QStringLiteral("#14382F"));
        QCOMPARE(config.appColor(AppColor::App::Notebook), QStringLiteral("chocolat"));
        QCOMPARE(config.warnings().size(), 2);
        QVERIFY(!config.writeAppColor(AppColor::App::Agents, QStringLiteral("bleu")));
        QVERIFY(!config.writeTheme(QStringLiteral("#123456")));
    }

    void fichierParDefautCompletEtCommente()
    {
        const QByteArray json = ConfigTemplate::full();
        QVERIFY(json.contains("//"));
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(JsonText::stripComments(json), &err);
        QCOMPARE(err.error, QJsonParseError::NoError);
        // Toutes les options y figurent (en ajouter une ici et dans ConfigTemplate::full()).
        const QStringList editorKeys = {
            "fontFamily", "fontSize", "tabWidth", "softTabs", "showLineNumbers",
            "highlightCurrentLine", "matchBraces", "folding", "indentGuides",
            "showWhitespace", "wordWrap", "autocomplete", "autocompleteMinLength",
            "lint", "restoreSession"};
        QStringList keys = doc.object().value("editor").toObject().keys();
        keys.sort();
        QStringList expected = editorKeys;
        expected.sort();
        QCOMPARE(keys, expected);
        QStringList terminalKeys = doc.object().value("terminal").toObject().keys();
        terminalKeys.sort();
        QCOMPARE(terminalKeys, (QStringList{"colorScheme", "fontFamily", "fontSize", "shell"}));
        QStringList aiKeys = doc.object().value("ai").toObject().keys();
        aiKeys.sort();
        QCOMPARE(aiKeys, (QStringList{"apiKey", "model", "url"}));
        QStringList notebookKeys = doc.object().value("notebook").toObject().keys();
        QCOMPARE(notebookKeys, (QStringList{QStringLiteral("path"), QStringLiteral("theme")}));
        QCOMPARE(doc.object().value("opencode").toObject().keys(), (QStringList{"folders", "program", "theme"}));
        QCOMPARE(doc.object().value("appBar").toBool(false), true);
        QVERIFY(doc.object().contains("theme"));
        QVERIFY(doc.object().contains("keymap"));
        // Liste des thèmes, avec leur lien, juste au-dessus de la clé.
        QVERIFY(json.contains(QByteArray(ThemeCatalog::configHelp() + "  \"theme\": \"minuit\",\n")));
    }
};

QTEST_GUILESS_MAIN(TestConfig)
#include "tst_config.moc"
