// Tests de ProjectIndex : rien de parcouru avant refresh, chemins relatifs triés, dossiers
// ignorés (.git, build, node_modules), fichiers cachés gardés, parcours en fond rafraîchi,
// changement de racine pendant un parcours.

#include "project/ProjectIndex.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

void touch(const QDir &dir, const QString &name)
{
    QVERIFY(dir.mkpath(QFileInfo(dir.filePath(name)).path()));
    QFile f(dir.filePath(name));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("x");
}

} // namespace

class TestProjectIndex : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void parcoursSynchrone()
    {
        QTemporaryDir tmp;
        const QDir dir(tmp.path());
        for (const char *name : {"b.txt", "a/z.cpp", "a/b/c.h", ".hidden", ".git/HEAD", "build/ik",
                                 "node_modules/x/index.js", "src/build/keep.txt"})
            touch(dir, QString::fromLatin1(name));
        const ProjectIndex::Scan scan = ProjectIndex::scan(tmp.path());
        QVERIFY(!scan.truncated);
        // Dans l'ordre des chemins ; « build » ignoré à tous les niveaux, comme FileSearch.
        QCOMPARE(scan.files, (QStringList{QStringLiteral(".hidden"), QStringLiteral("a/b/c.h"),
                                          QStringLiteral("a/z.cpp"), QStringLiteral("b.txt")}));
    }

    void paresseuxPuisEnFond()
    {
        QTemporaryDir tmp;
        const QDir dir(tmp.path());
        touch(dir, QStringLiteral("one.txt"));
        ProjectIndex index;
        index.setRoot(tmp.path());
        // Rien de parcouru tant que personne ne le demande.
        QVERIFY(!index.isReady());
        QVERIFY(!index.isRunning());
        QVERIFY(index.files().isEmpty());

        QSignalSpy updated(&index, &ProjectIndex::updated);
        index.refresh();
        QVERIFY(updated.wait(5000));
        QVERIFY(index.isReady());
        QCOMPARE(index.files(), QStringList{QStringLiteral("one.txt")});
        QCOMPARE(index.absolutePath(QStringLiteral("one.txt")), dir.filePath(QStringLiteral("one.txt")));

        // Nouveau fichier : vu au parcours suivant ; l'ancienne liste reste en attendant.
        touch(dir, QStringLiteral("two.txt"));
        index.refresh();
        QCOMPARE(index.files().size(), 1);
        QVERIFY(updated.wait(5000));
        QCOMPARE(index.files().size(), 2);
    }

    void changementDeRacine()
    {
        QTemporaryDir a;
        QTemporaryDir b;
        touch(QDir(a.path()), QStringLiteral("in-a.txt"));
        touch(QDir(b.path()), QStringLiteral("in-b.txt"));
        ProjectIndex index;
        QSignalSpy updated(&index, &ProjectIndex::updated);
        index.setRoot(a.path());
        index.refresh();
        // Racine changée avant la fin : le résultat de a ne doit jamais apparaître.
        index.setRoot(b.path());
        QVERIFY(!index.isReady());
        index.refresh();
        QVERIFY(updated.wait(5000));
        QCOMPARE(index.files(), QStringList{QStringLiteral("in-b.txt")});
        QTest::qWait(50);
        QCOMPARE(updated.size(), 1);
        // Même racine : liste gardée.
        index.setRoot(b.path());
        QVERIFY(index.isReady());
        // Sans racine : refresh ne fait rien.
        index.setRoot({});
        index.refresh();
        QVERIFY(!index.isRunning());
    }
};

QTEST_GUILESS_MAIN(TestProjectIndex)
#include "tst_projectindex.moc"
