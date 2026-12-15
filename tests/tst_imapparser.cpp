// Tests d'ImapParser : découpage du flux (littéraux, limites), valeurs, LIST, FETCH, noms de
// dossiers en UTF-7 modifié, mise entre guillemets.

#include "mail/ImapParser.h"

#include <QTest>

class TestImapParser : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void litteralCoupeNImporteOu()
    {
        const QByteArray first = "* 1 FETCH (UID 4 BODY[] {12}\r\nab\r\ncd)\r\n{9} FLAGS (\\Seen))\r\n";
        const QByteArray all = first + "a1 OK fini\r\n";
        for (qsizetype n = 0; n < first.size(); ++n)
            QCOMPARE(ImapParser::responseLength(all.left(n)), 0);
        QCOMPARE(ImapParser::responseLength(all), first.size());
        const auto fetch = ImapParser::parseFetch(ImapParser::parse(first));
        QVERIFY(fetch);
        QCOMPARE(fetch->sequence, 1u);
        QCOMPARE(fetch->uid, 4u);
        QCOMPARE(*fetch->body, QByteArray("ab\r\ncd)\r\n{9}"));
        QCOMPARE(fetch->flags, QByteArrayList{"\\Seen"});
    }

    void limites()
    {
        QCOMPARE(ImapParser::responseLength("* 1 FETCH (BODY[] {99999999999}\r\n"), -1);
        QCOMPARE(ImapParser::responseLength("* 1 FETCH (BODY[] {9000000}\r\n"), -1);
        QCOMPARE(ImapParser::responseLength(QByteArray(ImapParser::MaxLine + 1, 'x')), -1);
        // Littéral invalide : simple fin de ligne.
        QCOMPARE(ImapParser::responseLength("* OK {-3}\r\n"), 11);
        QVERIFY(ImapParser::parse("* " + QByteArray(100000, '(') + "\r\n").isEmpty());
    }

    void malFormeSansPlantage()
    {
        const QByteArray samples[] = {"", "\r\n", "* LIST", ")))(((", "\"jamais ferm\\", "* 1 FETCH (BODY[HEADER",
                                      "* x FETCH (UID)", "{5}\r\nab", "* LIST () NIL ()", "a { b }\r\n"};
        for (const QByteArray &sample : samples) {
            const QList<ImapValue> values = ImapParser::parse(sample);
            QVERIFY(!ImapParser::parseList(values));
            ImapParser::parseFetch(values);
        }
    }

    void corpsAvecChampsEtNil()
    {
        const auto fetch = ImapParser::parseFetch(ImapParser::parse(
            "* 7 FETCH (FLAGS () BODY[HEADER.FIELDS (FROM SUBJECT DATE)]<0> \"a\\\"b\" UID 9)\r\n"));
        QVERIFY(fetch);
        QCOMPARE(fetch->uid, 9u);
        QCOMPARE(*fetch->body, QByteArray("a\"b"));
        const auto nil = ImapParser::parseFetch(ImapParser::parse("* 7 FETCH (UID 9 BODY[] NIL)\r\n"));
        QVERIFY(nil && nil->body && nil->body->isEmpty());
        const auto flags = ImapParser::parseFetch(ImapParser::parse("* 7 FETCH (FLAGS (\\Seen))\r\n"));
        QVERIFY(flags && !flags->body && flags->uid == 0);
    }

    void dossiers()
    {
        const auto sent = ImapParser::parseList(ImapParser::parse("* LIST (\\Sent) \"/\" \"Envoy&AOk-s\"\r\n"));
        QVERIFY(sent);
        QCOMPARE(sent->rawName, QByteArray("Envoy&AOk-s"));
        QCOMPARE(sent->name, QStringLiteral("Envoyés"));
        QVERIFY(sent->selectable);
        const auto box = ImapParser::parseList(ImapParser::parse("* LIST (\\NoSelect) NIL {5}\r\nA \"B)\r\n"));
        QVERIFY(box);
        QCOMPARE(box->rawName, QByteArray("A \"B)"));
        QVERIFY(!box->selectable);
    }

    void nomsDeDossiers()
    {
        QCOMPARE(ImapParser::decodeMailboxName("INBOX"), QStringLiteral("INBOX"));
        QCOMPARE(ImapParser::decodeMailboxName("A &- B"), QStringLiteral("A & B"));
        QCOMPARE(ImapParser::decodeMailboxName("&ZeVnLIqe-/x"), QStringLiteral("日本語/x"));
        // Mal formés : tels quels.
        for (const char *raw : {"&AOk", "&!!-", "&A-"})
            QCOMPARE(ImapParser::decodeMailboxName(raw), QString::fromLatin1(raw));
    }

    void guillemets()
    {
        QCOMPARE(*ImapParser::quote("a\"b\\c"), QByteArray("\"a\\\"b\\\\c\""));
        QVERIFY(!ImapParser::quote("x\r\na2 DELETE INBOX"));
        QVERIFY(!ImapParser::quote(QByteArray("x\0y", 3)));
    }
};

QTEST_GUILESS_MAIN(TestImapParser)
#include "tst_imapparser.moc"
