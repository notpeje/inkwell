// Lecture et fabrication des mails : encodages, parties, HTML, contenu piégé, en-têtes.

#include "mail/ImapParser.h"
#include "mail/MailBuilder.h"
#include "mail/MimeMessage.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

class TestMimeMessage : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void enTetes()
    {
        QCOMPARE(MimeMessage::decodeHeader("=?utf-8?Q?R=C3=A9union_?= =?UTF-8?B?w6kgw6A=?= fin"), QStringLiteral("Réunion é à fin"));
        // Caractère coupé entre deux mots encodés.
        QCOMPARE(MimeMessage::decodeHeader("=?utf-8?Q?=C3?= =?utf-8?Q?=A9?="), QStringLiteral("é"));
        QCOMPARE(MimeMessage::decodeHeader("=?iso-8859-1?q?=E9t=E9?="), QStringLiteral("été"));
        QCOMPARE(MimeMessage::decodeHeader("=?windows-1252?Q?=80?="), QStringLiteral("€"));
        QCOMPARE(MimeMessage::decodeHeader("simple"), QStringLiteral("simple"));
        QCOMPARE(MimeMessage::header("A: 1\r\nSubject: un\r\n deux\r\nB: 2", "subject"), QByteArray("un deux"));
    }

    void adresses()
    {
        const auto list = MailAddress::parseList("\"Dupont, Jean\" <jean@x.fr>, seule@y.fr; =?utf-8?Q?Zo=C3=A9=2C?= <z@z.fr>");
        QCOMPARE(list.size(), 3);
        QCOMPARE(list[0].name, QStringLiteral("Dupont, Jean"));
        QCOMPARE(list[0].email, QStringLiteral("jean@x.fr"));
        QCOMPARE(list[1].email, QStringLiteral("seule@y.fr"));
        QCOMPARE(list[2].name, QStringLiteral("Zoé,"));
        QVERIFY(MailAddress::isValid(QStringLiteral("a.b+c@d.fr")));
        QVERIFY(!MailAddress::isValid(QStringLiteral("a@b.fr>\r\nRCPT TO:<c@d.fr")));
        QVERIFY(!MailAddress::isValid(QStringLiteral("rien")));
    }

    void parties()
    {
        const MimeMessage m = MimeMessage::parse(
            "From: a@b.fr\r\nSubject: t\r\nDate: Wed, 23 Dec 2026 18:00:00 +0100\r\n"
            "Content-Type: multipart/mixed; boundary=\"X\"\r\n\r\npreambule\r\n--X\r\n"
            "Content-Type: multipart/alternative; boundary=Y\r\n\r\n--Y\r\nContent-Type: text/plain; charset=iso-8859-1\r\n"
            "Content-Transfer-Encoding: quoted-printable\r\n\r\nD=E9j=E0 =\r\nvu\r\n--Y\r\nContent-Type: text/html\r\n\r\n<b>non</b>\r\n--Y--\r\n"
            "--X\r\nContent-Type: application/pdf\r\nContent-Transfer-Encoding: base64\r\n"
            "Content-Disposition: attachment; filename*0*=utf-8''%C3%A9t; filename*1*=%C3%A9.pdf\r\n\r\naGVsbG8=\r\n--X--\r\n");
        QCOMPARE(m.text, QStringLiteral("Déjà vu"));
        QCOMPARE(m.attachments.size(), 1);
        QCOMPARE(m.attachments[0].name, QStringLiteral("été.pdf"));
        QCOMPARE(m.attachments[0].data, QByteArray("hello"));
        QCOMPARE(m.date.toUTC().time(), QTime(17, 0));
    }

    void html()
    {
        const QString text = MimeMessage::htmlToText(QStringLiteral(
            "<style>p{color:red}</style><script>alert(1)</script><p>Bonjour&nbsp;toi</p><p></p><p></p><p></p>"
            "<p><a href=\"http://pirate.example/x\">https://mabanque.fr</a> et <a href=\"https://b.fr\">https://b.fr</a></p>"
            "<img src=\"file:///etc/passwd\">"));
        QVERIFY(text.startsWith(QStringLiteral("Bonjour toi\n")));
        QVERIFY(!text.contains(QStringLiteral("alert")));
        QVERIFY(!text.contains(QStringLiteral("color")));
        // La vraie adresse d'un lien trompeur se voit.
        QVERIFY(text.contains(QStringLiteral("https://mabanque.fr <http://pirate.example/x>")));
        QVERIFY(text.endsWith(QStringLiteral("et https://b.fr")));
        QVERIFY(!text.contains(QStringLiteral("\n\n\n")));
    }

    void pieges()
    {
        QCOMPARE(MimeMessage::safeFileName(QStringLiteral("../../.bashrc")), QStringLiteral("_.._.bashrc"));
        QCOMPARE(MimeMessage::safeFileName(QStringLiteral("..")), QStringLiteral("piece-jointe"));
        QVERIFY(!MimeMessage::safeFileName(QStringLiteral("a\u202Efdp.exe")).contains(QChar(0x202E)));
        // Imbrication sans fin, séparateur qui ne finit jamais, message vide.
        QByteArray deep;
        for (int i = 0; i < 2000; ++i)
            deep += "Content-Type: multipart/mixed; boundary=b" + QByteArray::number(i) + "\r\n\r\n--b" + QByteArray::number(i) + "\r\n";
        MimeMessage::parse(deep);
        MimeMessage::parse({});
        MimeMessage::parse("Content-Type: multipart/mixed; boundary=\"\"\r\n\r\n--\r\n--\r\n");
        MimeMessage::parse("Content-Type: text/plain\r\nContent-Transfer-Encoding: quoted-printable\r\n\r\n=");
        QVERIFY(ImapParser::parse(QByteArray(100000, '(')).size() <= 1);
        QCOMPARE(ImapParser::responseSize("* 1 FETCH (BODY[] {99999999999}\r\n"), -1);
    }

    void imap()
    {
        const QByteArray response = "1 FETCH (UID 7 FLAGS (\\Seen) BODY[HEADER.FIELDS (FROM TO)] {5}\r\na)\"\r\n X \"q\\\"r\" Y NIL)\r\n";
        QCOMPARE(ImapParser::responseSize(response + "* suite"), response.size());
        QCOMPARE(ImapParser::responseSize(response.chopped(1)), 0);
        const auto v = ImapParser::parse(response);
        QCOMPARE(v.size(), 3);
        QCOMPARE(v[2].after("uid").text, QByteArray("7"));
        QVERIFY(v[2].after("FLAGS").items.at(0).isAtom("\\Seen"));
        QCOMPARE(v[2].after("BODY[HEADER.FIELDS (FROM TO)]").text, QByteArray("a)\"\r\n"));
        QCOMPARE(v[2].after("X").text, QByteArray("q\"r"));
        QCOMPARE(ImapParser::decodeFolder("Envoy&AOk-s &- co"), QStringLiteral("Envoyés & co"));
        QCOMPARE(ImapParser::quoted("a\"b"), QByteArray("\"a\\\"b\""));
        QVERIFY(ImapParser::quoted("é").isEmpty());
    }

    void fabriquer()
    {
        QTemporaryDir tmp;
        const QString file = tmp.filePath(QStringLiteral("été 1.txt"));
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("contenu");
        f.close();
        MailDraft d;
        d.to = QStringLiteral("\"Zoé, chef\" <z@z.fr>");
        d.bcc = QStringLiteral("secret@s.fr");
        d.subject = QStringLiteral("Un sujet très long avec des accents éèà pour dépasser largement une seule ligne €\r\nBcc: pirate@p.fr");
        d.text = QStringLiteral("Salut\n.\nligne é");
        d.attachments = {file};
        const auto r = MailBuilder::build(d, {QStringLiteral("Moi"), QStringLiteral("moi@m.fr")});
        QCOMPARE(r.error, QString());
        QCOMPARE(r.recipients, QStringList({QStringLiteral("z@z.fr"), QStringLiteral("secret@s.fr")}));
        QVERIFY(!r.data.contains("secret"));
        QVERIFY(!r.data.contains("\r\nBcc"));
        for (const QByteArray &line : r.data.split('\n'))
            QVERIFY(line.size() < 200);
        const MimeMessage m = MimeMessage::parse(r.data);
        QCOMPARE(m.to[0].name, QStringLiteral("Zoé, chef"));
        QCOMPARE(m.subject, d.subject.simplified());
        QCOMPARE(m.text, d.text);
        QCOMPARE(m.attachments.value(0).name, QStringLiteral("été 1.txt"));
        QCOMPARE(m.attachments.value(0).data, QByteArray("contenu"));
        QVERIFY(m.date.isValid());

        d.to = QStringLiteral("pas une adresse");
        QVERIFY(!MailBuilder::build(d, {{}, QStringLiteral("moi@m.fr")}).error.isEmpty());
        d = {};
        QVERIFY(!MailBuilder::build(d, {{}, QStringLiteral("moi@m.fr")}).error.isEmpty());
    }

    void repondre()
    {
        MimeMessage m = MimeMessage::parse("From: \"Dupont, Jean\" <jean@x.fr>\r\nTo: moi@m.fr, autre@o.fr\r\nCc: JEAN@x.fr\r\n"
                                           "Subject: Bonjour\r\nMessage-ID: <1@x>\r\nReferences: <0@x>\r\n\r\nligne\r\n> avant");
        MailDraft d = MailBuilder::reply(m, false, QStringLiteral("moi@m.fr"));
        QCOMPARE(d.to, QStringLiteral("\"Dupont, Jean\" <jean@x.fr>"));
        QVERIFY(d.cc.isEmpty());
        QCOMPARE(d.subject, QStringLiteral("Re: Bonjour"));
        QVERIFY(d.text.contains(QStringLiteral("> ligne\n>> avant")));
        d = MailBuilder::reply(m, true, QStringLiteral("moi@m.fr"));
        QCOMPARE(d.cc, QStringLiteral("autre@o.fr"));
        const QByteArray data = MailBuilder::build(d, {{}, QStringLiteral("moi@m.fr")}).data;
        QVERIFY(data.contains("In-Reply-To: <1@x>\r\n"));
        QCOMPARE(MimeMessage::header(data, "References"), QByteArray("<0@x> <1@x>"));
        m.subject = QStringLiteral("RE: déjà");
        QCOMPARE(MailBuilder::reply(m, false, {}).subject, QStringLiteral("RE: déjà"));
    }

    void piecesJointesDansUneAutreForme()
    {
        // Apple Mail : le PDF est à côté du HTML, dans la seconde forme du texte.
        const MimeMessage m = MimeMessage::parse(
            "Content-Type: multipart/alternative; boundary=A\n\n--A\nContent-Type: text/plain\n\nbonjour\n"
            "--A\nContent-Type: multipart/mixed; boundary=B\n\n--B\nContent-Type: text/html\n\n<b>bonjour</b>\n"
            "--B\nContent-Type: image/png; name=logo.png\nContent-ID: <1>\n\nPNG\n"
            "--B\nContent-Type: application/pdf\nContent-Disposition: inline; filename=f.pdf\n\nPDF\n--B--\n--A--\n");
        QCOMPARE(m.text, QStringLiteral("bonjour"));
        QCOMPARE(m.attachments.size(), 1);   // ni le HTML, ni son image
        QCOMPARE(m.attachments.first().name, QStringLiteral("f.pdf"));
    }

    void commentaires()
    {
        const QDateTime date = MimeMessage::parse("Date: Wed, 23 Dec 2026 10:00:00 +0100 (CET)\n\nx").date;
        QCOMPARE(date.toUTC(), QDateTime(QDate(2026, 12, 23), QTime(9, 0), QTimeZone::UTC));
        const auto list = MailAddress::parseList("jean@x.fr (Dupont, Jean), Paul (Compta) <paul@x.fr>, \"Zoé :(\" <z@x.fr>, a@x.fr");
        QCOMPARE(list.size(), 4);
        QCOMPARE(list.at(0).email, QStringLiteral("jean@x.fr"));
        QCOMPARE(list.at(0).name, QStringLiteral("Dupont, Jean"));
        QCOMPARE(list.at(1).name, QStringLiteral("Paul (Compta)"));
        QCOMPARE(list.at(1).email, QStringLiteral("paul@x.fr"));
        QCOMPARE(list.at(2).email, QStringLiteral("z@x.fr"));
        QCOMPARE(list.at(3).email, QStringLiteral("a@x.fr"));
    }
};

QTEST_MAIN(TestMimeMessage)
#include "tst_mimemessage.moc"
