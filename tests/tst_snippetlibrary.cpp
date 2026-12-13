// Tests de SnippetLibrary : snippets fournis par langage, fichier perso (ajout, remplacement,
// « * », liste de lignes, commentaires), JSON invalide toléré, recherche du préfixe.

#include "editor/LexerFactory.h"
#include "editor/SnippetLibrary.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

namespace {

void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

std::optional<SnippetLibrary::Entry> byPrefix(const QList<SnippetLibrary::Entry> &list, const QString &prefix)
{
    for (const SnippetLibrary::Entry &e : list) {
        if (e.prefix == prefix)
            return e;
    }
    return std::nullopt;
}

} // namespace

class TestSnippetLibrary : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void snippetsFournis()
    {
        SnippetLibrary lib;
        const auto python = lib.snippets(QStringLiteral("python"));
        QCOMPARE(byPrefix(python, QStringLiteral("env"))->body, QStringLiteral("#!/usr/bin/env python3\n"));
        QVERIFY(byPrefix(python, QStringLiteral("class")));
        QVERIFY(byPrefix(python, QStringLiteral("bp")));     // ajouté : breakpoint()
        QVERIFY(!byPrefix(python, QStringLiteral("enc")));   // retiré : inutile en Python 3
        QVERIFY(!byPrefix(python, QStringLiteral("env3")));
        QVERIFY(!python.first().user);
        // Triés par préfixe.
        for (qsizetype i = 1; i < python.size(); ++i)
            QVERIFY(python.at(i - 1).prefix < python.at(i).prefix);

        // C++ : ceux du C, plus les siens ; le C n'a pas ceux du C++.
        QVERIFY(byPrefix(lib.snippets(QStringLiteral("cpp")), QStringLiteral("main")));
        QVERIFY(byPrefix(lib.snippets(QStringLiteral("cpp")), QStringLiteral("cout")));
        QVERIFY(!byPrefix(lib.snippets(QStringLiteral("c")), QStringLiteral("cout")));
        // Texte brut : « lorem » et « legal » ; langage sans snippets fournis : rien.
        QVERIFY(byPrefix(lib.snippets(QString()), QStringLiteral("lorem")));
        QVERIFY(lib.snippets(QStringLiteral("yaml")).isEmpty());
    }

    void langagesFournisConnus()
    {
        for (const QString &lang : SnippetLibrary::builtinLanguages()) {
            if (lang != QLatin1String("text"))
                QVERIFY2(LexerFactory::language(lang), qPrintable(lang));
        }
    }

    void fichierPerso()
    {
        QTemporaryDir tmp;
        const QString path = SnippetLibrary::pathNextTo(tmp.filePath(QStringLiteral("config.json")));
        QCOMPARE(path, tmp.filePath(QStringLiteral("snippets.json")));
        writeFile(path, R"({
            // commentaire accepté
            "python": {
                "Ma classe": {"prefix": "class", "body": "class ${1:X}:\n\t$0"},
                "Lignes": {"prefix": "zz", "body": ["a", "\tb"]}
            },
            "*": {"Signature": {"prefix": "sig", "body": "-- moi", "description": "ma signature"}}
        })");
        SnippetLibrary lib(path);
        QVERIFY(lib.loadUser());
        QVERIFY2(lib.warnings().isEmpty(), qPrintable(lib.warnings().join(QLatin1Char('\n'))));
        const auto python = lib.snippets(QStringLiteral("python"));
        const auto cls = byPrefix(python, QStringLiteral("class"));
        QCOMPARE(cls->name, QStringLiteral("Ma classe"));   // remplace celui fourni
        QVERIFY(cls->user);
        QCOMPARE(byPrefix(python, QStringLiteral("zz"))->body, QStringLiteral("a\n\tb"));
        QVERIFY(byPrefix(python, QStringLiteral("env")));   // les autres restent
        QCOMPARE(byPrefix(python, QStringLiteral("sig"))->description, QStringLiteral("ma signature"));
        QVERIFY(byPrefix(lib.snippets(QStringLiteral("yaml")), QStringLiteral("sig")));
        QVERIFY(!byPrefix(lib.snippets(QStringLiteral("bash")), QStringLiteral("zz")));

        // Fichier supprimé : plus de snippets perso.
        QFile::remove(path);
        QVERIFY(lib.loadUser());
        QCOMPARE(byPrefix(lib.snippets(QStringLiteral("python")), QStringLiteral("class"))->user, false);
    }

    void jsonInvalideGardeLesPrecedents()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("snippets.json"));
        writeFile(path, R"({"bash": {"A": {"prefix": "aa", "body": "x"}}})");
        SnippetLibrary lib(path);
        QVERIFY(lib.loadUser());
        writeFile(path, R"({"bash": {"A": {"prefix": "aa", "body": "x"},}})");
        QVERIFY(!lib.loadUser());
        QVERIFY(lib.lastError().contains(QStringLiteral("JSON invalide")));
        QVERIFY(byPrefix(lib.snippets(QStringLiteral("bash")), QStringLiteral("aa")));
        writeFile(path, "[]");
        QVERIFY(!lib.loadUser());
    }

    void entreesInvalidesSignalees()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("snippets.json"));
        writeFile(path, R"({
            "klingon": {"A": {"prefix": "aa", "body": "x"}},
            "bash": {"Sans corps": {"prefix": "bb"}, "Espace": {"prefix": "a b", "body": "x"}, "Rien": 3},
            "python": 4
        })");
        SnippetLibrary lib(path);
        QVERIFY(lib.loadUser());
        QCOMPARE(lib.warnings().size(), 5);
        QVERIFY(!byPrefix(lib.snippets(QStringLiteral("bash")), QStringLiteral("bb")));
    }

    void prefixeAvantLeCurseur()
    {
        SnippetLibrary lib;
        const QString py = QStringLiteral("python");
        QCOMPARE(lib.matchBefore(py, QStringLiteral("    class"))->prefix, QStringLiteral("class"));
        QCOMPARE(lib.matchBefore(py, QStringLiteral("env"))->prefix, QStringLiteral("env"));
        QVERIFY(!lib.matchBefore(py, QStringLiteral("subclass")));   // milieu d'un mot
        QVERIFY(!lib.matchBefore(py, QStringLiteral("    ")));
        QVERIFY(!lib.matchBefore(py, QString()));
        // Le plus long gagne : « tryef » plutôt que « try ».
        QCOMPARE(lib.matchBefore(py, QStringLiteral("tryef"))->prefix, QStringLiteral("tryef"));
        // Préfixe sans lettre au début : pas besoin d'un début de mot.
        QCOMPARE(lib.matchBefore(QStringLiteral("javascript"), QStringLiteral("x/**"))->prefix, QStringLiteral("/**"));
    }

    void fichierPersoCree()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("sous/snippets.json"));
        SnippetLibrary lib(path);
        QVERIFY(lib.ensureUserFile());
        QVERIFY(QFile::exists(path));
        QVERIFY(lib.loadUser());   // l'exemple, commenté, se relit sans erreur
        QVERIFY(lib.warnings().isEmpty());
        // Jamais réécrit.
        writeFile(path, "{}");
        QVERIFY(lib.ensureUserFile());
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("{}"));
    }
};

QTEST_GUILESS_MAIN(TestSnippetLibrary)
#include "tst_snippetlibrary.moc"
