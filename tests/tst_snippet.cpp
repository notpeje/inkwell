// Tests de Snippet : analyse du corps (syntaxe TextMate de Pulsar) et texte produit,
// plus un garde-fou sur les snippets fournis (repris de Pulsar et convertis).

#include "editor/Snippet.h"
#include "editor/SnippetLibrary.h"

#include <QTest>

using Field = Snippet::Field;

class TestSnippet : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void champsSimples()
    {
        const auto x = Snippet::expand(QStringLiteral("for $1 in $2:"));
        QCOMPARE(x.text, QStringLiteral("for  in :"));
        QCOMPARE(x.fields, (QList<Field>{{1, 4, 0}, {2, 8, 0}}));
    }

    void champAvecDefaut()
    {
        const auto x = Snippet::expand(QStringLiteral("${1:foo} bar$0"));
        QCOMPARE(x.text, QStringLiteral("foo bar"));
        QCOMPARE(x.fields, (QList<Field>{{1, 0, 3}, {0, 7, 0}}));
    }

    void champsImbriques()
    {
        // Comme les assertions Python de Pulsar : « ${3:, '${4:message}'} ».
        const auto x = Snippet::expand(QStringLiteral("f(${1:a}${2:, ${3:b}})"));
        QCOMPARE(x.text, QStringLiteral("f(a, b)"));
        QCOMPARE(x.fields, (QList<Field>{{1, 2, 1, -1}, {2, 3, 3, -1}, {3, 5, 1, 1}}));
    }

    void miroirs()
    {
        auto x = Snippet::expand(QStringLiteral("${1:x} = $1;"));
        QCOMPARE(x.text, QStringLiteral("x = x;"));
        QCOMPARE(x.fields, (QList<Field>{{1, 0, 1}, {1, 4, 1}}));
        // Miroir placé avant le champ qui donne le défaut.
        x = Snippet::expand(QStringLiteral("$1 ${1:ab}"));
        QCOMPARE(x.text, QStringLiteral("ab ab"));
        QCOMPARE(x.fields, (QList<Field>{{1, 0, 2}, {1, 3, 2}}));
        // Défaut qui se cite lui-même : pas de boucle sans fin.
        x = Snippet::expand(QStringLiteral("${1:a$1}"));
        QCOMPARE(x.text, QStringLiteral("aa"));
    }

    void echappementsEtTexteMalForme()
    {
        QCOMPARE(Snippet::expand(QStringLiteral("\\$1 \\} \\\\ \\n")).text, QStringLiteral("$1 } \\ \\n"));
        QVERIFY(Snippet::expand(QStringLiteral("\\$1")).fields.isEmpty());
        QCOMPARE(Snippet::expand(QStringLiteral("${1:abc")).text, QStringLiteral("${1:abc"));
        QCOMPARE(Snippet::expand(QStringLiteral("cost: 5$")).text, QStringLiteral("cost: 5$"));
        QCOMPARE(Snippet::expand(QStringLiteral("a } b")).text, QStringLiteral("a } b"));
        // « \} » dans un défaut : accolade littérale (setTimeout du JavaScript de Pulsar).
        const auto x = Snippet::expand(QStringLiteral("${2:function () {\\n\\}}"));
        QCOMPARE(x.text, QStringLiteral("function () {\\n}"));
        QCOMPARE(x.fields, (QList<Field>{{2, 0, 16}}));
    }

    void variablesEtTransformations()
    {
        QCOMPARE(Snippet::expand(QStringLiteral("${TM_FILENAME:x}y$TM_X")).text, QStringLiteral("xy"));
        // Transformation non gérée : simple miroir.
        const auto x = Snippet::expand(QStringLiteral("${1:a} ${1/(.*)/$1/}"));
        QCOMPARE(x.text, QStringLiteral("a a"));
        QCOMPARE(x.fields.size(), 2);
    }

    void indentationEtFinsDeLigne()
    {
        Snippet::Format format;
        format.indentUnit = QStringLiteral("    ");
        format.newline = QStringLiteral("\r\n  ");
        const auto x = Snippet::expand(QStringLiteral("if ${1:x}:\n\t${2:pass}"), format);
        QCOMPARE(x.text, QStringLiteral("if x:\r\n      pass"));
        QCOMPARE(x.fields, (QList<Field>{{1, 3, 1}, {2, 13, 4}}));
    }

    void caracteresHorsAscii()
    {
        const auto x = Snippet::expand(QStringLiteral("« ${1:été} »"));
        QCOMPARE(x.text, QStringLiteral("« été »"));
        QCOMPARE(x.fields, (QList<Field>{{1, 2, 3}}));
    }

    // Tous les snippets fournis : préfixe sans espace, corps lisible (aucun « ${ » ni
    // « $1 » laissé tel quel par une construction mal formée), au moins du texte.
    void snippetsFournisLisibles()
    {
        const QStringList languages = SnippetLibrary::builtinLanguages();
        QVERIFY(languages.contains(QStringLiteral("python")));
        SnippetLibrary library;
        int count = 0;
        for (const QString &lang : languages) {
            const auto entries = library.snippets(lang == QLatin1String("text") ? QString() : lang);
            QVERIFY2(!entries.isEmpty(), qPrintable(lang));
            for (const SnippetLibrary::Entry &e : entries) {
                const auto x = Snippet::expand(e.body);
                const QString where = lang + QStringLiteral(" / ") + e.name;
                QVERIFY2(!e.prefix.contains(QLatin1Char(' ')), qPrintable(where));
                QVERIFY2(!x.text.isEmpty() || !x.fields.isEmpty(), qPrintable(where));
                QVERIFY2(!x.text.contains(QStringLiteral("${")), qPrintable(where + QStringLiteral(" : ") + x.text));
                for (const Field &f : x.fields)
                    QVERIFY2(f.start >= 0 && f.start + f.length <= x.text.size(), qPrintable(where));
                ++count;
            }
        }
        QVERIFY(count > 300);
    }
};

QTEST_GUILESS_MAIN(TestSnippet)
#include "tst_snippet.moc"
