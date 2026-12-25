// Langue de l'interface : choix, installation, et contrôle des fichiers translations/ik_*.ts
// (rien d'oublié, paramètres gardés, mots-clés du cahier reconnus).

#include "app/HealthCheck.h"
#include "config/Config.h"
#include "config/ConfigTemplate.h"
#include "config/JsonText.h"
#include "config/Language.h"
#include "editor/SnippetLibrary.h"
#include "notebook/NoteTemplates.h"
#include "notebook/NotebookNames.h"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>
#include <QXmlStreamReader>

namespace {

struct Message
{
    QString context;
    QString source;
    QStringList translations;   // plusieurs formes avec %n
    bool plural = false;
    bool finished = true;
};

QList<Message> readTs(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QXmlStreamReader xml(&file);
    QList<Message> messages;
    QString context;
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement())
            continue;
        const QString tag = xml.name().toString();
        if (tag == QLatin1String("name")) {
            context = xml.readElementText();
        } else if (tag == QLatin1String("message")) {
            messages << Message{context, {}, {}, xml.attributes().hasAttribute(QLatin1String("numerus")), true};
        } else if (tag == QLatin1String("source")) {
            messages.last().source = xml.readElementText();
        } else if (tag == QLatin1String("translation")) {
            messages.last().finished = !xml.attributes().hasAttribute(QLatin1String("type"));
            if (!messages.last().plural)
                messages.last().translations << xml.readElementText();
        } else if (tag == QLatin1String("numerusform")) {
            messages.last().translations << xml.readElementText();
        }
    }
    return xml.hasError() ? QList<Message>() : messages;
}

// Paramètres d'un texte (%1, %n), triés, sans doublon.
QStringList parameters(const QString &text)
{
    static const QRegularExpression parameter(QStringLiteral("%(\\d+|n)"));
    QStringList found;
    for (auto it = parameter.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    found.removeDuplicates();
    return found;
}

} // namespace

class TestLanguage : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void cleanup() { Language::install(qApp, QStringLiteral("fr")); }

    void choix()
    {
        const QString fallback = Language::codes().contains(QStringLiteral("en")) ? QStringLiteral("en")
                                                                                 : QStringLiteral("fr");
        QCOMPARE(Language::codes().first(), QStringLiteral("fr"));
        QCOMPARE(Language::pick(QStringLiteral("fr"), {QStringLiteral("en-US")}), QStringLiteral("fr"));
        QCOMPARE(Language::pick({}, {QStringLiteral("fr-CA"), QStringLiteral("en")}), QStringLiteral("fr"));
        QCOMPARE(Language::pick({}, {QStringLiteral("fr_BE")}), QStringLiteral("fr"));
        // Première langue connue parmi celles du système ; aucune : l'anglais.
        QCOMPARE(Language::pick({}, {QStringLiteral("pl-PL"), QStringLiteral("fr")}), QStringLiteral("fr"));
        QCOMPARE(Language::pick({}, {QStringLiteral("pl-PL")}), fallback);
        QCOMPARE(Language::pick({}, {QStringLiteral("C")}), fallback);
        QCOMPARE(Language::pick(QStringLiteral("klingon"), {QStringLiteral("fr")}), QStringLiteral("fr"));
        for (const QString &code : Language::codes()) {
            QCOMPARE(Language::pick(code, {}), code);
            QVERIFY(!Language::nativeName(code).isEmpty());
        }
    }

    void reglage()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        const auto write = [&](const QByteArray &json) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(json);
        };
        Config config(path);
        write("{\"language\": \"fr\"}");
        QVERIFY(config.load());
        QCOMPARE(config.language(), QStringLiteral("fr"));
        QVERIFY(config.warnings().isEmpty());
        write("{\"language\": \"klingon\"}");
        QVERIFY(config.load());
        QVERIFY(config.language().isEmpty());
        QCOMPARE(config.warnings().size(), 1);
        write("{}");
        QVERIFY(config.load());
        QVERIFY(config.language().isEmpty());
        QVERIFY(config.warnings().isEmpty());
    }

    void fichiers_data()
    {
        QTest::addColumn<QString>("path");
        const QDir dir(QStringLiteral(IK_TRANSLATIONS_DIR));
        for (const QString &name : dir.entryList({QStringLiteral("ik_*.ts")}))
            QTest::newRow(qPrintable(name)) << dir.filePath(name);
        if (dir.entryList({QStringLiteral("ik_*.ts")}).isEmpty())
            QTest::newRow("aucun") << QString();
    }

    void fichiers()
    {
        QFETCH(QString, path);
        if (path.isEmpty())
            QSKIP("aucune traduction");
        const QList<Message> messages = readTs(path);
        QVERIFY(messages.size() > 700);
        QStringList problems;
        for (const Message &m : messages) {
            const QString where = m.context + QStringLiteral(" | ") + m.source.left(60);
            if (!m.finished || m.translations.isEmpty() || m.translations.contains(QString()))
                problems << QStringLiteral("pas traduit : ") + where;
            if (m.plural && m.translations.size() != 2)
                problems << QStringLiteral("deux formes attendues : ") + where;
            for (const QString &t : m.translations) {
                // Le singulier peut se passer de %n.
                QStringList got = parameters(t), wanted = parameters(m.source);
                if (m.plural) {
                    got.removeAll(QStringLiteral("%n"));
                    wanted.removeAll(QStringLiteral("%n"));
                }
                if (got != wanted)
                    problems << QStringLiteral("paramètres : ") + where;
                if (m.source.count(QLatin1Char('\n')) != t.count(QLatin1Char('\n')) && !m.source.contains(QLatin1String("// ")))
                    problems << QStringLiteral("sauts de ligne : ") + where;
                const auto edge = [](const QString &s) {
                    return std::pair(s.startsWith(QLatin1Char(' ')), s.endsWith(QLatin1Char(' ')));
                };
                if (m.source != QLatin1String(" ; ") && edge(m.source) != edge(t))
                    problems << QStringLiteral("espaces de bord : ") + where;
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
    }

    void langues_data()
    {
        QTest::addColumn<QString>("code");
        for (const QString &code : Language::codes())
            QTest::newRow(qPrintable(code)) << code;
    }

    void langues()
    {
        QFETCH(QString, code);
        Language::install(qApp, code);
        QCOMPARE(Language::current(), code);
        QCOMPARE(QLocale().language(), QLocale(code).language());
        QCOMPARE(QCoreApplication::translate("MainWindow", "Quitter") == QLatin1String("Quitter"),
                 code == QLatin1String("fr"));

        // config.json et snippets.json créés dans cette langue restent lisibles.
        for (const QByteArray &file : {ConfigTemplate::full(), SnippetLibrary::userTemplate()}) {
            QJsonParseError error;
            QJsonDocument::fromJson(JsonText::stripComments(file), &error);
            QCOMPARE(error.error, QJsonParseError::NoError);
        }
        QVERIFY(!HealthCheck::report({}).isEmpty());

        // Modèles fournis : dossier, titre, date et curseur compris.
        QTemporaryDir notebook;
        const NoteTemplates templates(notebook.path());
        templates.installDefaults(notebook.filePath(QStringLiteral(".inkwell/modeles")));
        QCOMPARE(templates.names().size(), 2);
        for (const QString &name : templates.names()) {
            NoteTemplates::Note note;
            QVERIFY(templates.instantiate(name, QStringLiteral("Essai"), QDateTime::currentDateTime(), &note));
            QVERIFY(!note.folder.isEmpty());
            QVERIFY(note.line > 0);
            QVERIFY(note.text.contains(QLatin1String("# Essai")));
            QVERIFY2(!note.text.contains(QLatin1String("{{")), qPrintable(note.text));
        }
        // Reconnus ensuite dans toute autre langue.
        const QString created = templates.dir();
        for (const QString &other : Language::codes()) {
            Language::install(qApp, other);
            QCOMPARE(templates.dir(), created);
        }
    }

    void listeDeTachesGardee()
    {
        // La liste d'un cahier déjà commencé reste la même, quelle que soit la langue.
        for (const QString &creator : Language::codes()) {
            QTemporaryDir notebook;
            Language::install(qApp, creator);
            const QString todo = NotebookNames::todoFile(notebook.path());
            QVERIFY(todo.endsWith(QLatin1String(".todo")));
            QFile file(todo);
            QVERIFY(file.open(QIODevice::WriteOnly));
            for (const QString &other : Language::codes()) {
                Language::install(qApp, other);
                QCOMPARE(NotebookNames::todoFile(notebook.path()), todo);
            }
        }
    }
};

QTEST_MAIN(TestLanguage)
#include "tst_language.moc"
