// Tests de TextSearch : recherche vers l'avant et l'arrière, reprise au début, casse,
// mot entier, expressions régulières (invalides, vides, groupes), remplacement.

#include "editor/EditorTab.h"
#include "editor/TextSearch.h"

#include <QElapsedTimer>
#include <QTest>

using Match = TextSearch::Match;
using Options = TextSearch::Options;

namespace {

Options literal(const QString &p, bool cs = false, bool word = false)
{
    return Options{p, cs, word, false};
}

Options regex(const QString &p, bool cs = false, bool word = false)
{
    return Options{p, cs, word, true};
}

QList<QString> texts(const QsciScintilla &e, const QList<Match> &matches)
{
    QList<QString> list;
    for (const Match &m : matches)
        list << e.text(static_cast<int>(m.start), static_cast<int>(m.end));
    return list;
}

} // namespace

class TestTextSearch : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void versLAvant()
    {
        EditorTab e;
        e.setText(QStringLiteral("abc Foo foo foobar"));
        bool wrapped = true;
        auto m = TextSearch::find(&e, literal(QStringLiteral("foo")), 0, true, true, &wrapped);
        QVERIFY(m);
        QCOMPARE(*m, (Match{4, 7}));   // casse ignorée par défaut
        QVERIFY(!wrapped);
        m = TextSearch::find(&e, literal(QStringLiteral("foo")), 7);
        QCOMPARE(*m, (Match{8, 11}));
        // Reprise au début.
        m = TextSearch::find(&e, literal(QStringLiteral("foo")), 13, true, true, &wrapped);
        QCOMPARE(*m, (Match{4, 7}));
        QVERIFY(wrapped);
        QVERIFY(!TextSearch::find(&e, literal(QStringLiteral("foo")), 13, true, false));
    }

    void versLArriere()
    {
        EditorTab e;
        e.setText(QStringLiteral("foo bar foo bar foo"));
        auto m = TextSearch::find(&e, literal(QStringLiteral("foo")), 8, false);
        QCOMPARE(*m, (Match{0, 3}));   // finit avant 8
        m = TextSearch::find(&e, literal(QStringLiteral("foo")), 11, false);
        QCOMPARE(*m, (Match{8, 11}));
        bool wrapped = false;
        m = TextSearch::find(&e, literal(QStringLiteral("foo")), 0, false, true, &wrapped);
        QCOMPARE(*m, (Match{16, 19}));
        QVERIFY(wrapped);
        m = TextSearch::find(&e, regex(QStringLiteral("f.o")), 11, false);
        QCOMPARE(*m, (Match{8, 11}));
    }

    void casseEtMotEntier()
    {
        EditorTab e;
        e.setText(QStringLiteral("Foo foo foobar"));
        QCOMPARE(TextSearch::findAll(&e, literal(QStringLiteral("foo"))).size(), 3);
        QCOMPARE(TextSearch::findAll(&e, literal(QStringLiteral("foo"), true)).size(), 2);
        QCOMPARE(TextSearch::findAll(&e, literal(QStringLiteral("foo"), false, true)).size(), 2);
        QCOMPARE(TextSearch::findAll(&e, literal(QStringLiteral("foo"), true, true)),
                 (QList<Match>{{4, 7}}));
        QCOMPARE(TextSearch::findAll(&e, regex(QStringLiteral("fo+"), false, true)).size(), 2);
        QCOMPARE(TextSearch::findAll(&e, literal(QStringLiteral("foo")), 2).size(), 2);   // limite
    }

    void accentsUtf8()
    {
        EditorTab e;
        e.setText(QStringLiteral("éte ÉTÉ été"));
        const auto all = TextSearch::findAll(&e, literal(QStringLiteral("été")));
        QCOMPARE(texts(e, all), (QList<QString>{QStringLiteral("ÉTÉ"), QStringLiteral("été")}));
        QCOMPARE(TextSearch::findAll(&e, literal(QStringLiteral("été"), true)).size(), 1);
    }

    void regexEtInvalide()
    {
        EditorTab e;
        e.setText(QStringLiteral("x = 12;\ny = 345;"));
        QCOMPARE(texts(e, TextSearch::findAll(&e, regex(QStringLiteral("\\d+")))),
                 (QList<QString>{QStringLiteral("12"), QStringLiteral("345")}));
        QCOMPARE(TextSearch::findAll(&e, regex(QStringLiteral("^\\w"))).size(), 2);
        QString error;
        QVERIFY(!TextSearch::isValid(regex(QStringLiteral("(abc")), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(TextSearch::findAll(&e, regex(QStringLiteral("(abc"))).isEmpty());
        QVERIFY(TextSearch::isValid(regex(QStringLiteral("(abc)"))));
        QVERIFY(!TextSearch::isValid(literal(QString())));
        // Le texte d'une recherche littérale n'est pas une regex.
        QVERIFY(TextSearch::isValid(literal(QStringLiteral("(abc"))));
    }

    void occurrencesVides()
    {
        EditorTab e;
        e.setText(QStringLiteral("a\nb\nc"));
        QCOMPARE(TextSearch::findAll(&e, regex(QStringLiteral("^"))).size(), 3);
        // Vers l'arrière aussi (Scintilla seul ne les trouve pas).
        QCOMPARE(*TextSearch::find(&e, regex(QStringLiteral("^")), 3, false), (Match{2, 2}));
        QCOMPARE(*TextSearch::find(&e, regex(QStringLiteral("$")), 3, false), (Match{3, 3}));
        QCOMPARE(*TextSearch::find(&e, regex(QStringLiteral("$")), 0, false), (Match{5, 5}));   // reprise
        QCOMPARE(TextSearch::replaceAll(&e, regex(QStringLiteral("^")), QStringLiteral("# ")), 3);
        QCOMPARE(e.text(), QStringLiteral("# a\n# b\n# c"));
        e.setText(QStringLiteral("a\nb"));
        QCOMPARE(TextSearch::replaceAll(&e, regex(QStringLiteral("$")), QStringLiteral(";")), 2);
        QCOMPARE(e.text(), QStringLiteral("a;\nb;"));
    }

    // Le std::regex de Scintilla plantait dès 12 000 caractères, et gelait sur (a+)+$.
    void ligneGeanteEtRegexCouteuse()
    {
        EditorTab e;
        e.setText(QString(500000, QLatin1Char('a')) + QStringLiteral("b\nx = 1"));
        QElapsedTimer clock;
        clock.start();
        QVERIFY(TextSearch::findAll(&e, regex(QStringLiteral(".*x"))).size() == 1);
        QCOMPARE(*TextSearch::find(&e, regex(QStringLiteral("a+b")), 0), (Match{0, 500001}));
        TextSearch::findAll(&e, regex(QStringLiteral("(a|b)*c")));
        // Lignes toutes coûteuses : abandon au bout de quelques-unes.
        e.setText(QString(QString(40, QLatin1Char('a')) + QStringLiteral("b\n")).repeated(2000));
        QVERIFY(TextSearch::findAll(&e, regex(QStringLiteral("(a+)+$"))).isEmpty());
        QVERIFY(clock.elapsed() < 10000);
    }

    // Positions en octets : accents et emoji avant l'occurrence, sur la même ligne.
    void regexApresAccents()
    {
        EditorTab e;
        e.setText(QStringLiteral("é😀a1\r\né a2 a3"));
        const auto all = TextSearch::findAll(&e, regex(QStringLiteral("a(\\d)")));
        QCOMPARE(texts(e, all), (QList<QString>{QStringLiteral("a1"), QStringLiteral("a2"), QStringLiteral("a3")}));
        QCOMPARE(*TextSearch::find(&e, regex(QStringLiteral("a\\d")), all.at(1).end), all.at(2));
        QCOMPARE(*TextSearch::find(&e, regex(QStringLiteral("a\\d")), all.at(2).start, false), all.at(1));
        QCOMPARE(TextSearch::captures(&e, regex(QStringLiteral("a(\\d)")), all.at(2)).value(1), QStringLiteral("3"));
        QVERIFY(TextSearch::replace(&e, regex(QStringLiteral("a(\\d)")), all.at(1), QStringLiteral("<$1>")) > 0);
        QCOMPARE(e.text(), QStringLiteral("é😀a1\r\né <2> a3"));
    }

    void remplacerUne()
    {
        EditorTab e;
        e.setText(QStringLiteral("foo foo"));
        const Options o = literal(QStringLiteral("foo"));
        QCOMPARE(TextSearch::replace(&e, o, {4, 7}, QStringLiteral("barre")), 9L);
        QCOMPARE(e.text(), QStringLiteral("foo barre"));
        QCOMPARE(TextSearch::replace(&e, o, {4, 7}, QStringLiteral("x")), -1L);   // plus là
        QCOMPARE(e.text(), QStringLiteral("foo barre"));
    }

    void remplacerToutUneAnnulation()
    {
        EditorTab e;
        e.setText(QStringLiteral("foo Foo foofoo"));
        e.SendScintilla(QsciScintillaBase::SCI_EMPTYUNDOBUFFER);
        QCOMPARE(TextSearch::replaceAll(&e, literal(QStringLiteral("foo")), QStringLiteral("foo!")), 4);
        QCOMPARE(e.text(), QStringLiteral("foo! foo! foo!foo!"));   // pas de boucle sur le texte inséré
        e.undo();
        QCOMPARE(e.text(), QStringLiteral("foo Foo foofoo"));
        QVERIFY(!e.isUndoAvailable());
    }

    void groupesDeRemplacement()
    {
        EditorTab e;
        e.setText(QStringLiteral("nom=Ada; age=36;"));
        QCOMPARE(TextSearch::replaceAll(&e, regex(QStringLiteral("(\\w+)=(\\w+)")), QStringLiteral("$2:$1 [$&] $$")), 2);
        QCOMPARE(e.text(), QStringLiteral("Ada:nom [nom=Ada] $; 36:age [age=36] $;"));
        e.setText(QStringLiteral("a;b"));
        QCOMPARE(TextSearch::replaceAll(&e, regex(QStringLiteral(";")), QStringLiteral("\\n\\t\\\\")), 1);
        QCOMPARE(e.text(), QStringLiteral("a\n\t\\b"));
        // Hors regex, le texte est inséré tel quel.
        e.setText(QStringLiteral("a;b"));
        TextSearch::replaceAll(&e, literal(QStringLiteral(";")), QStringLiteral("$1\\n"));
        QCOMPARE(e.text(), QStringLiteral("a$1\\nb"));
    }
};

QTEST_MAIN(TestTextSearch)
#include "tst_textsearch.moc"
