// Tests de SearchPattern : motif littéral (caractères spéciaux), casse avec accents,
// mot entier, regex (invalide, ^ et $ par ligne, \r\n), remplacement à la Pulsar.

#include "editor/SearchPattern.h"

#include <QTest>

namespace {

SearchPattern pattern(const QString &p, bool cs = false, bool word = false, bool regex = false)
{
    return SearchPattern(TextSearch::Options{p, cs, word, regex});
}

QStringList found(const SearchPattern &sp, const QString &text)
{
    QStringList list;
    for (const SearchPattern::Occurrence &o : sp.findAll(text))
        list << text.mid(o.start, o.length);
    return list;
}

} // namespace

class TestSearchPattern : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void litteral()
    {
        const SearchPattern sp = pattern(QStringLiteral("a.b("));
        QVERIFY(sp.isValid());
        QCOMPARE(found(sp, QStringLiteral("a.b( axb( A.B(")), (QStringList{QStringLiteral("a.b("), QStringLiteral("A.B(")}));
        QCOMPARE(sp.findAll(QStringLiteral("xx a.b(")).first().start, 3);
        QVERIFY(!pattern(QString()).isValid());
        QVERIFY(pattern(QString()).errorString().isEmpty());
    }

    void casseEtAccents()
    {
        QCOMPARE(found(pattern(QStringLiteral("été")), QStringLiteral("été ÉTÉ Été")).size(), 3);
        QCOMPARE(found(pattern(QStringLiteral("été"), true), QStringLiteral("été ÉTÉ Été")).size(), 1);
    }

    void motEntier()
    {
        const QString text = QStringLiteral("foo foobar _foo foo2 (foo) éfoo");
        QCOMPARE(found(pattern(QStringLiteral("foo"), false, true), text).size(), 2);
        QCOMPARE(found(pattern(QStringLiteral("fo+"), false, true, true), text).size(), 2);
    }

    void regex()
    {
        const SearchPattern bad = pattern(QStringLiteral("(abc"), false, false, true);
        QVERIFY(!bad.isValid());
        QVERIFY(!bad.errorString().isEmpty());
        QVERIFY(bad.findAll(QStringLiteral("abc")).isEmpty());
        // ^ et $ à chaque ligne, \r\n compris.
        const QString text = QStringLiteral("a1\r\nb2\nc3");
        QCOMPARE(found(pattern(QStringLiteral("^\\w"), false, false, true), text),
                 (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}));
        QCOMPARE(found(pattern(QStringLiteral("\\d$"), false, false, true), text),
                 (QStringList{QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3")}));
        QCOMPARE(pattern(QStringLiteral("$"), false, false, true).replaceAll(text, QStringLiteral(";")),
                 QStringLiteral("a1;\r\nb2;\nc3;"));
        QCOMPARE(pattern(QStringLiteral("x"), false, false, true).findAll(QStringLiteral("xxxx"), 2).size(), 2);
    }

    void remplacement()
    {
        int count = 0;
        const SearchPattern sp = pattern(QStringLiteral("(\\w+)=(\\w+)"), false, false, true);
        QCOMPARE(sp.replaceAll(QStringLiteral("nom=Ada; age=36"), QStringLiteral("$2:$1 [$&] $$\\t"), &count),
                 QStringLiteral("Ada:nom [nom=Ada] $\t; 36:age [age=36] $\t"));
        QCOMPARE(count, 2);
        // Hors regex : texte inséré tel quel.
        QCOMPARE(pattern(QStringLiteral("="))
                     .replaceAll(QStringLiteral("a=b"), QStringLiteral("$1\\n"), &count),
                 QStringLiteral("a$1\\nb"));
        QCOMPARE(pattern(QStringLiteral("zz")).replaceAll(QStringLiteral("abc"), QStringLiteral("x"), &count),
                 QStringLiteral("abc"));
        QCOMPARE(count, 0);
        const auto occ = sp.findAll(QStringLiteral("k=v")).first();
        QCOMPARE(sp.replacementFor(occ, QStringLiteral("$2$1$9")), QStringLiteral("vk"));
    }
};

QTEST_MAIN(TestSearchPattern)
#include "tst_searchpattern.moc"
