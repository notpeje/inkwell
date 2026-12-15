// Tests de MimeMessage : en-têtes encodés, dates, corps (base64, quoted-printable, jeux de
// caractères), multipart, HTML converti en texte, pièces jointes, messages mal formés.

#include "mail/MimeMessage.h"

#include <QTest>

class TestMimeMessage : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void enTetes()
    {
        QCOMPARE(MimeMessage::decodeHeader("=?UTF-8?B?UsOpdW5pb24=?= demain"), QStringLiteral("Réunion demain"));
        QCOMPARE(MimeMessage::decodeHeader("=?iso-8859-1?q?caf=E9_noir?="), QStringLiteral("café noir"));
        // Mots voisins réunis, même avec un caractère coupé entre les deux.
        QCOMPARE(MimeMessage::decodeHeader("=?utf-8?Q?=C3?= =?utf-8?Q?=A9t=C3=A9?="), QStringLiteral("été"));
        QCOMPARE(MimeMessage::decodeHeader("été"), QStringLiteral("été"));       // UTF-8 brut
        QCOMPARE(MimeMessage::decodeHeader("\xe9t\xe9"), QStringLiteral("été")); // Latin-1 brut
        QCOMPARE(MimeMessage::decodeHeader("a = b ?"), QStringLiteral("a = b ?"));
        // Ni retour à la ligne caché, ni changement de sens d'écriture.
        QCOMPARE(MimeMessage::decodeHeader("=?utf-8?Q?a=0D=0AObjet:_faux?="), QStringLiteral("a Objet: faux"));
        QCOMPARE(MimeMessage::decodeHeader("=?utf-8?Q?x=E2=80=AEy?="), QStringLiteral("xy"));
    }

    void dates()
    {
        const QDateTime expected(QDate(2026, 12, 14), QTime(8, 0), QTimeZone::UTC);
        QCOMPARE(MimeMessage::parseDate("Mon, 14 Dec 2026 09:00:00 +0100 (CET)"), expected);
        QCOMPARE(MimeMessage::parseDate("14 Dec 2026 08:00:00 GMT"), expected);
        QVERIFY(!MimeMessage::parseDate("hier").isValid());
        QVERIFY(!MimeMessage::parseDate("").isValid());
    }

    void corpsEncodes()
    {
        const auto m = MimeMessage::parse("Subject: un\r\n  titre\r\nContent-Type: text/plain; charset=\"iso-8859-1\"\r\n"
                                          "Content-Transfer-Encoding: quoted-printable\r\n\r\nl'=E9t=E9 est =\r\nlong\r\n");
        QCOMPARE(m.subject, QStringLiteral("un titre"));
        QCOMPARE(m.text, QStringLiteral("l'été est long\n"));
        QVERIFY(!m.fromHtml);
        const auto b = MimeMessage::parse("Content-Type: text/plain; charset=utf-8\nContent-Transfer-Encoding: BASE64\n\nw6l0\nw6k=\n");
        QCOMPARE(b.text, QStringLiteral("été"));
        // Jeu inconnu ou absent : UTF-8 si valide, sinon Latin-1.
        QCOMPARE(MimeMessage::decodeText("\xe9", "inconnu"), QStringLiteral("é"));
        QCOMPARE(MimeMessage::decodeText("\x80", "iso-8859-1"), QStringLiteral("€"));
    }

    void texteBrutPrefere()
    {
        const auto m = MimeMessage::parse(
            "Content-Type: multipart/mixed; boundary=\"ext\"\r\n\r\npréambule\r\n--ext\r\n"
            "Content-Type: multipart/alternative; boundary=in\r\n\r\n"
            "--in\r\nContent-Type: text/plain\r\n\r\nversion texte\r\n"
            "--in\r\nContent-Type: text/html\r\n\r\n<b>version html</b>\r\n--in--\r\n"
            "--ext\r\nContent-Type: application/pdf; name=x.pdf\r\n"
            "Content-Disposition: attachment; filename*=UTF-8''relev%C3%A9.pdf\r\n\r\nJVBERi0=\r\n"
            "--ext\r\nContent-Type: image/png\r\n\r\nx\r\n"
            "--ext\r\nContent-Type: text/plain\r\nContent-Disposition: attachment;\r\n filename=\"a;b.txt\"\r\n\r\ncaché\r\n"
            "--ext--\r\népilogue");
        QCOMPARE(m.text.trimmed(), QStringLiteral("version texte"));
        QVERIFY(!m.fromHtml);
        QCOMPARE(m.attachments, (QStringList{QStringLiteral("relevé.pdf"), QStringLiteral("(image/png)"),
                                             QStringLiteral("a;b.txt")}));
    }

    void htmlSeul()
    {
        const auto m = MimeMessage::parse(
            "Content-Type: text/html; charset=utf-8\r\n\r\n<html><head><style>p{color:red}</style>"
            "<script>alert(1)</script></head><body><p>Bonjour &amp; bienvenue</p>"
            "<img src=\"http://example.org/pixel.png\"><p>été</p></body></html>");
        QVERIFY(m.fromHtml);
        QVERIFY(m.text.contains(QStringLiteral("Bonjour & bienvenue")));
        QVERIFY(m.text.contains(QStringLiteral("été")));
        for (const char *absent : {"<", "alert", "color", "pixel"})
            QVERIFY2(!m.text.contains(QLatin1String(absent)), qPrintable(m.text));
    }

    void nomDePieceJointeEnMorceaux()
    {
        const auto m = MimeMessage::parse("Content-Type: application/zip\r\nContent-Disposition: attachment;"
                                          " filename*0*=UTF-8''%C3%A9t;\r\n filename*1=\"e.zip\"\r\n\r\n");
        QCOMPARE(m.attachments, QStringList{QStringLiteral("éte.zip")});
    }

    void malForme()
    {
        // Coupé au milieu d'une partie : ce qui est là est lu.
        QCOMPARE(MimeMessage::parse("Content-Type: multipart/mixed; boundary=b\r\n\r\n--b\r\n\r\ndébut cou").text,
                 QStringLiteral("début cou"));
        QVERIFY(MimeMessage::parse("").text.isEmpty());
        QCOMPARE(MimeMessage::parse("Content-Type: multipart/mixed\r\n\r\nx").attachments.size(), 1);   // sans boundary
        // Parties emboîtées sans fin (même séparateur) : borné.
        QByteArray nested;
        for (int i = 0; i < 2000; ++i)
            nested += "Content-Type: multipart/mixed; boundary=b" + QByteArray::number(i) + "\r\n\r\n--b"
                      + QByteArray::number(i) + "\r\n";
        QVERIFY(MimeMessage::parse(nested).text.isEmpty());
    }
};

QTEST_MAIN(TestMimeMessage)
#include "tst_mimemessage.moc"
