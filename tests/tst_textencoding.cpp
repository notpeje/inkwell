// Tests de TextEncoding : aucun octet perdu entre lecture et écriture.

#include "editor/TextEncoding.h"

#include <QTest>

using Id = TextEncoding::Id;

class TestTextEncoding : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void allerRetour_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::addColumn<int>("encoding");
        QTest::addColumn<QString>("text");
        QTest::newRow("vide") << QByteArray() << int(Id::Utf8) << QString();
        QTest::newRow("utf8") << QByteArray("\xC3\xA9") << int(Id::Utf8) << QStringLiteral("é");
        QTest::newRow("bom") << QByteArray("\xEF\xBB\xBFx") << int(Id::Utf8) << QStringLiteral("x");
        QTest::newRow("latin1") << QByteArray("\xE9t\xE9") << int(Id::Latin1) << QStringLiteral("été");
        // Suite UTF-8 incomplète en fin de fichier.
        QTest::newRow("latin1 fin") << QByteArray("caf\xE9") << int(Id::Latin1) << QStringLiteral("café");
        QTest::newRow("cp1252") << QByteArray("\x80 \x93\xE9\x94") << int(Id::Windows1252) << QStringLiteral("€ “é”");
        // UTF-8 avec un octet abîmé : lisible de travers, mais rien n'est perdu.
        QTest::newRow("mélange") << QByteArray("\xC3\xA9 \xE9") << int(Id::Latin1) << QStringLiteral("Ã© é");
    }

    void allerRetour()
    {
        QFETCH(QByteArray, data);
        QFETCH(int, encoding);
        QFETCH(QString, text);
        const TextEncoding::Decoded d = TextEncoding::decode(data);
        QVERIFY(!d.invalid);
        QCOMPARE(int(d.encoding), encoding);
        QCOMPARE(d.text, text);
        QCOMPARE(TextEncoding::encode(d.text, d.encoding, d.bom), data);
        QCOMPARE(TextEncoding::fromKey(TextEncoding::key(d.encoding)), d.encoding);
    }

    void tousLesOctets()
    {
        for (int i = 1; i < 256; ++i) {
            const QByteArray data("\xE9" + QByteArray(1, char(i)) + "\xE9 ");
            const TextEncoding::Decoded d = TextEncoding::decode(data);
            if (!d.invalid)
                QCOMPARE(TextEncoding::encode(d.text, d.encoding), data);
        }
    }

    void binaire()
    {
        QVERIFY(TextEncoding::decode(QByteArray("\x89PNG\0\xE9", 6)).invalid);
        QVERIFY(TextEncoding::decode(QByteArray("\xE9\x81")).invalid);   // sans caractère en 1252
        QVERIFY(TextEncoding::decode(QByteArray("a\0b", 3)).invalid);   // UTF-8 valide, mais binaire
    }

    void caractereAbsent()
    {
        qsizetype at = -1;
        QVERIFY(!TextEncoding::encode(QStringLiteral("ab€"), Id::Latin1, false, &at));
        QCOMPARE(at, 2);
        QVERIFY(!TextEncoding::encode(QStringLiteral("\u0081"), Id::Windows1252));
    }
};

QTEST_APPLESS_MAIN(TestTextEncoding)
#include "tst_textencoding.moc"
