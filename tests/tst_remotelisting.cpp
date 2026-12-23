// Transferts, partie pure : listes de dossiers, noms dangereux, configuration de curl.

#include "net/CurlCommand.h"
#include "transfer/RemoteListing.h"
#include "transfer/RemoteSite.h"

#include <QElapsedTimer>
#include <QTest>

class TestRemoteListing : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void unix_()
    {
        const auto e = RemoteListing::parse("total 12\r\n"
                                            "drwxr-xr-x    3 peje     peje          100 Dec 23 18:09 .\r\n"
                                            "drwxr-xr-x    2 peje     peje           60 Dec 23 18:09 sous dossier\r\n"
                                            "-rw-rw-r--    1 peje     peje      1234567 Jan  3 2025 a b [1].txt\n"
                                            "lrwxrwxrwx    1 peje     peje            4 Dec 23 18:09 lien -> sous\n"
                                            "-rw-r--r--+   1 un deux  12 2026-01-02 10:11 iso.txt\n"
                                            "srw-r--r--    1 a b 0 Dec 23 18:09 prise\n");
        QCOMPARE(e.size(), 4);
        QCOMPARE(e[0].name, QStringLiteral("sous dossier"));
        QCOMPARE(e[0].type, RemoteEntry::Type::Folder);
        QCOMPARE(e[1].name, QStringLiteral("a b [1].txt"));
        QCOMPARE(e[1].size, 1234567);
        QCOMPARE(e[1].date, QStringLiteral("Jan 3 2025"));
        QCOMPARE(e[2].name, QStringLiteral("lien"));
        QCOMPARE(e[2].type, RemoteEntry::Type::Link);
        QCOMPARE(e[3].name, QStringLiteral("iso.txt"));
        QCOMPARE(e[3].size, 12);
    }

    void windows()
    {
        const auto e = RemoteListing::parse("12-23-26  06:09PM       <DIR>          Mes sites\r\n"
                                            "12-23-26  06:09PM                 1234 page.html\r\n");
        QCOMPARE(e.size(), 2);
        QCOMPARE(e[0].type, RemoteEntry::Type::Folder);
        QCOMPARE(e[0].name, QStringLiteral("Mes sites"));
        QCOMPARE(e[1].size, 1234);
    }

    void nomsDangereux()
    {
        const auto e = RemoteListing::parse("-rw-r--r-- 1 a b 1 Dec 23 18:09 ../../.bashrc\n"
                                            "-rw-r--r-- 1 a b 1 Dec 23 18:09 x\rDELE y\n"
                                            "-rw-r--r-- 1 a b 1 Dec 23 18:09 \xe9t\xe9\n");
        QCOMPARE(e.size(), 3);
        for (const RemoteEntry &entry : e)
            QVERIFY(!entry.usable);
        QVERIFY(!RemoteListing::isSafeName(QStringLiteral("..")));
        QVERIFY(!RemoteListing::isSafeName(QStringLiteral("a\nb")));
        QVERIFY(RemoteListing::isSafeName(QStringLiteral("...")));
        QVERIFY(RemoteListing::isSafeName(QStringLiteral(".htaccess")));
    }

    void chemins()
    {
        QCOMPARE(RemoteListing::parentPath(QStringLiteral("/a/b")), QStringLiteral("/a"));
        QCOMPARE(RemoteListing::parentPath(QStringLiteral("/a")), QStringLiteral("/"));
        QCOMPARE(RemoteListing::parentPath(QStringLiteral("/")), QStringLiteral("/"));
        QCOMPARE(RemoteListing::join(QStringLiteral("/"), QStringLiteral("a")), QStringLiteral("/a"));
        QCOMPARE(RemoteListing::sizeText(999), QStringLiteral("999 o"));
        QVERIFY(RemoteListing::sizeText(1400000).endsWith(QStringLiteral("Mo")));
    }

    void configurationCurl()
    {
        // Rien ne sort des guillemets.
        QCOMPARE(CurlCommand::option("user", QStringLiteral("a\"b\\c\nurl = \"x")),
                 QByteArray("user = \"a\\\"b\\\\c\\nurl = \\\"x\"\n"));

        ServerSettings s;
        s.host = QStringLiteral("exemple.fr");
        s.user = QStringLiteral("moi");
        s.password = QStringLiteral("mdp");
        s.port = 2222;
        QByteArray c = RemoteSite(s).list(QStringLiteral("/a b/#1"));
        QVERIFY(c.contains("url = \"sftp://exemple.fr:2222/a%20b/%231/\""));
        QVERIFY(c.contains("user = \"moi:mdp\""));
        c = RemoteSite(s).rename(QStringLiteral("/x\"y"), QStringLiteral("/z"));
        QVERIFY(c.contains("quote = \"rename \\\"/x\\\\\\\"y\\\" \\\"/z\\\"\""));

        s.protocol = ServerSettings::Protocol::Ftps;
        c = RemoteSite(s).upload(QStringLiteral("/tmp/f"), QStringLiteral("/d/f"));
        QVERIFY(c.contains("ssl-reqd\n"));
        QVERIFY(c.contains("url = \"ftp://exemple.fr:2222/%2Fd/f\""));
        s.port = 990;
        QVERIFY(RemoteSite(s).list(QStringLiteral("/")).contains("url = \"ftps://exemple.fr:990/%2F\""));
        s.host = QStringLiteral("pirate.fr/x?");
        QVERIFY(!RemoteSite(s).problem().isEmpty());
    }

    void pieges()
    {
        QElapsedTimer timer;
        timer.start();
        for (const char *unit : {"1", "1 ", " ", "a", "1 Dec "}) {
            const QByteArray line = QByteArray(unit).repeated(4000 / qsizetype(qstrlen(unit)));
            RemoteListing::parse(QByteArray("-rwxrwxrwx 1 " + line + '\n').repeated(200));
            QVERIFY(RemoteListing::parse("-rwxrwxrwx 1 " + line.repeated(100)).isEmpty());   // ligne géante
        }
        QVERIFY2(timer.elapsed() < 5000, qPrintable(QString::number(timer.elapsed())));
        // « fdp.exe » s'afficherait « exe.pdf » ; un emoji composé reste permis.
        QVERIFY(!RemoteListing::isSafeName(QStringLiteral("a\u202Efdp.exe")));
        QVERIFY(RemoteListing::isSafeName(QStringLiteral("\U0001F468\u200D\U0001F469.png")));
    }
};

QTEST_GUILESS_MAIN(TestRemoteListing)
#include "tst_remotelisting.moc"
