// Tests de FileSearch : fichiers parcourus (dossiers ignorés, binaires, trop gros, pas
// UTF-8), lignes et colonnes, texte des éditeurs ouverts, limite, fil de fond,
// annulation, remplacement dans un fichier (BOM gardé), liens symboliques (sortants
// écartés, jamais réécrits).

#include "DiskFull.h"

#include "project/FileSearch.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

void write(const QDir &dir, const QString &name, const QByteArray &bytes)
{
    QVERIFY(dir.mkpath(QFileInfo(dir.filePath(name)).path()));
    QFile f(dir.filePath(name));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

QByteArray read(const QDir &dir, const QString &name)
{
    QFile f(dir.filePath(name));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

TextSearch::Options options(const QString &p, bool regex = false)
{
    return TextSearch::Options{p, false, false, regex};
}

} // namespace

class TestFileSearch : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_tmp;
    QDir m_dir;

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_tmp.isValid());
        m_dir = QDir(m_tmp.path());
        write(m_dir, QStringLiteral("b.txt"), "rien\nun foo ici\r\nfoo et foo\n");
        write(m_dir, QStringLiteral("a/c.cpp"), "int foo;\n");
        write(m_dir, QStringLiteral("a/.cache/x.txt"), "foo\n");
        write(m_dir, QStringLiteral(".git/config"), "foo\n");
        write(m_dir, QStringLiteral("build/out.txt"), "foo\n");
        write(m_dir, QStringLiteral("node_modules/m/i.js"), "foo\n");
        write(m_dir, QStringLiteral("bin.dat"), QByteArray("foo\0foo", 7));
        write(m_dir, QStringLiteral("latin1.txt"), "foo \xe9t\xe9\n");
        write(m_dir, QStringLiteral(".cachee"), "foo\n");   // fichier caché : cherché
        write(m_dir, QStringLiteral("gros.txt"), QByteArray(FileSearch::MaxFileSize + 1, 'f'));
    }

    void fichiersParcourus()
    {
        QStringList rel;
        for (const QString &f : FileSearch::collectFiles(m_dir.path()))
            rel << m_dir.relativeFilePath(f);
        QCOMPARE(rel, (QStringList{QStringLiteral(".cachee"), QStringLiteral("a/c.cpp"), QStringLiteral("b.txt"),
                                   QStringLiteral("bin.dat"), QStringLiteral("gros.txt"),
                                   QStringLiteral("latin1.txt")}));
        QString text, error;
        QVERIFY(!FileSearch::readText(m_dir.filePath(QStringLiteral("bin.dat")), &text, &error));
        QVERIFY(!FileSearch::readText(m_dir.filePath(QStringLiteral("latin1.txt")), &text, &error));
        QVERIFY(!FileSearch::readText(m_dir.filePath(QStringLiteral("gros.txt")), &text, &error));
        QVERIFY(FileSearch::readText(m_dir.filePath(QStringLiteral("b.txt")), &text, &error));
    }

    void lignesEtColonnes()
    {
        const QString text = QStringLiteral("rien\nun foo ici\r\nfoo et foo\rx foo");
        const QList<SearchHit> hits = FileSearch::hitsIn(text, SearchPattern(options(QStringLiteral("foo"))), -1);
        QCOMPARE(hits.size(), 4);
        QCOMPARE(hits[0].line, 1);
        QCOMPARE(hits[0].column, 3);
        QCOMPARE(hits[0].length, 3);
        QCOMPARE(hits[0].lineText, QStringLiteral("un foo ici"));
        QCOMPARE(hits[1].line, 2);
        QCOMPARE(hits[2].line, 2);
        QCOMPARE(hits[2].column, 7);
        QCOMPARE(hits[3].line, 3);   // \r seul : fin de ligne
        QCOMPARE(hits[3].lineText, QStringLiteral("x foo"));
        // Occurrence sur deux lignes : longueur coupée à la fin de la première.
        const auto multi = FileSearch::hitsIn(text, SearchPattern(options(QStringLiteral("ici\\s+foo"), true)), -1);
        QCOMPARE(multi.size(), 1);
        QCOMPARE(multi[0].length, 3);
        QCOMPARE(multi[0].captures.first(), QStringLiteral("ici\r\nfoo"));
    }

    void rechercheComplete()
    {
        std::atomic<bool> cancel{false};
        QList<FileHits> files;
        FileSearch::Request request{m_dir.path(), options(QStringLiteral("foo")), {}};
        // Fichier ouvert : le texte de l'éditeur compte, pas celui du disque.
        request.openTexts.insert(QFileInfo(m_dir.filePath(QStringLiteral("a/c.cpp"))).canonicalFilePath(),
                                 QStringLiteral("foo foo foo"));
        const auto summary = FileSearch::run(request, cancel, [&files](const FileHits &f) { files << f; });
        QCOMPARE(files.size(), 3);
        QCOMPARE(files[0].displayName, QStringLiteral(".cachee"));
        QCOMPARE(files[1].displayName, QStringLiteral("a/c.cpp"));
        QCOMPARE(files[1].hits.size(), 3);
        QCOMPARE(files[2].displayName, QStringLiteral("b.txt"));
        QCOMPARE(files[2].hits.size(), 3);
        QCOMPARE(summary.filesMatched, 3);
        QCOMPARE(summary.hits, 7);
        QCOMPARE(summary.filesSearched, 3);
        QVERIFY(!summary.truncated);
        // Motif invalide : rien.
        files.clear();
        FileSearch::run({m_dir.path(), options(QStringLiteral("(x"), true), {}}, cancel,
                        [&files](const FileHits &f) { files << f; });
        QVERIFY(files.isEmpty());
        // Annulée d'avance : rien.
        cancel = true;
        QVERIFY(FileSearch::run(request, cancel, [&files](const FileHits &f) { files << f; }).cancelled);
        QVERIFY(files.isEmpty());
    }

    void limiteDOccurrences()
    {
        QTemporaryDir tmp;
        QDir dir(tmp.path());
        write(dir, QStringLiteral("x.txt"), QByteArray(FileSearch::HitLimit + 5, 'x'));
        write(dir, QStringLiteral("y.txt"), "x");
        std::atomic<bool> cancel{false};
        int hits = 0;
        const auto summary = FileSearch::run({dir.path(), options(QStringLiteral("x")), {}}, cancel,
                                             [&hits](const FileHits &f) { hits += f.hits.size(); });
        QCOMPARE(hits, FileSearch::HitLimit);
        QVERIFY(summary.truncated);
    }

    void filDeFond()
    {
        FileSearch search;
        QSignalSpy found(&search, &FileSearch::fileFound);
        QSignalSpy finished(&search, &FileSearch::finished);
        search.start({m_dir.path(), options(QStringLiteral("foo")), {}});
        QVERIFY(finished.wait(5000));
        QCOMPARE(found.size(), 3);
        QCOMPARE(found.at(2).at(0).value<FileHits>().displayName, QStringLiteral("b.txt"));
        QCOMPARE(finished.at(0).at(0).value<FileSearch::Summary>().hits, 5);
        // Une recherche relancée remplace la précédente : seuls ses résultats arrivent.
        found.clear();
        finished.clear();
        search.start({m_dir.path(), options(QStringLiteral("rien")), {}});
        search.start({m_dir.path(), options(QStringLiteral("int")), {}});
        QVERIFY(finished.wait(5000));
        QTest::qWait(50);
        QCOMPARE(finished.size(), 1);
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.at(0).at(0).value<FileHits>().displayName, QStringLiteral("a/c.cpp"));
        // Annulée : plus rien n'arrive.
        found.clear();
        search.start({m_dir.path(), options(QStringLiteral("foo")), {}});
        search.cancel();
        QVERIFY(!search.isRunning());
        QTest::qWait(50);
        QVERIFY(found.isEmpty());
    }

    void remplacerDansUnFichier()
    {
        QTemporaryDir tmp;
        QDir dir(tmp.path());
        write(dir, QStringLiteral("r.txt"), "\xEF\xBB\xBFk=v\r\nk2=v2\n");
        QString error;
        const SearchPattern sp(options(QStringLiteral("(\\w+)=(\\w+)"), true));
        QCOMPARE(FileSearch::replaceInFile(dir.filePath(QStringLiteral("r.txt")), sp, QStringLiteral("$2=$1"), &error), 2);
        QCOMPARE(read(dir, QStringLiteral("r.txt")), QByteArray("\xEF\xBB\xBFv=k\r\nv2=k2\n"));
        QCOMPARE(FileSearch::replaceInFile(dir.filePath(QStringLiteral("r.txt")), SearchPattern(options(QStringLiteral("zz"))),
                                           QStringLiteral("y"), &error),
                 0);
        write(dir, QStringLiteral("b.bin"), QByteArray("k=v\0", 4));
        QCOMPARE(FileSearch::replaceInFile(dir.filePath(QStringLiteral("b.bin")), sp, QStringLiteral("x"), &error), -1);
        QVERIFY(!error.isEmpty());
        QCOMPARE(read(dir, QStringLiteral("b.bin")), QByteArray("k=v\0", 4));
    }

    void liensSymboliques()
    {
        // Projet piégé : un lien vers un fichier hors du projet n'est ni parcouru ni
        // réécrit ; un lien interne est parcouru, mais seule sa cible est remplacée.
        QTemporaryDir tmp;
        QDir dir(tmp.path());
        write(dir, QStringLiteral("dehors/secret.txt"), "SECRET\n");
        write(dir, QStringLiteral("projet/vrai.txt"), "SECRET\n");
        QVERIFY(QFile::link(QStringLiteral("../dehors/secret.txt"), dir.filePath(QStringLiteral("projet/sortant.txt"))));
        QVERIFY(QFile::link(QStringLiteral("vrai.txt"), dir.filePath(QStringLiteral("projet/interne.txt"))));
        const QDir projet(dir.filePath(QStringLiteral("projet")));
        QStringList names;
        for (const QString &path : FileSearch::collectFiles(projet.path()))
            names << projet.relativeFilePath(path);
        QCOMPARE(names, (QStringList{QStringLiteral("interne.txt"), QStringLiteral("vrai.txt")}));
        // La recherche saute le lien interne : sa cible n'est comptée qu'une fois.
        std::atomic<bool> cancel{false};
        QStringList found;
        FileSearch::run({projet.path(), options(QStringLiteral("SECRET")), {}}, cancel,
                        [&found](const FileHits &f) { found << f.displayName; });
        QCOMPARE(found, QStringList{QStringLiteral("vrai.txt")});

        const SearchPattern sp(options(QStringLiteral("SECRET")));
        QString error;
        QCOMPARE(FileSearch::replaceInFile(projet.filePath(QStringLiteral("sortant.txt")), sp, QStringLiteral("X"), &error), -1);
        QVERIFY(!error.isEmpty());
        QCOMPARE(FileSearch::replaceInFile(projet.filePath(QStringLiteral("interne.txt")), sp, QStringLiteral("X"), &error), -1);
        QCOMPARE(read(dir, QStringLiteral("dehors/secret.txt")), QByteArray("SECRET\n"));
        QCOMPARE(read(dir, QStringLiteral("projet/vrai.txt")), QByteArray("SECRET\n"));
    }

    void disquePlein()
    {
        QTemporaryDir dir;
        const QByteArray original = QByteArray("ancien texte\n").repeated(20000);
        const QString path = dir.filePath(QStringLiteral("source.cpp"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(original);
        f.close();
        QString error;
        int count = 0;
        {
            const DiskFull full(50000);
            count = FileSearch::replaceInFile(path, SearchPattern(options(QStringLiteral("ancien"))),
                                              QStringLiteral("nouveau"), &error);
        }
        QCOMPARE(count, -1);
        QVERIFY(!error.isEmpty());
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.readAll() == original);
    }

    void ligneEnormePartagee()
    {
        // Fichier minifié : une copie de la ligne par occurrence prendrait des Go.
        const QString text = QStringLiteral("/* licence */\n") + QStringLiteral("ab ").repeated(1000);
        const QList<SearchHit> hits = FileSearch::hitsIn(text, SearchPattern(options(QStringLiteral("a"))), 500);
        QCOMPARE(hits.size(), 500);
        QCOMPARE(hits.last().lineText.size(), 3000);
        QVERIFY(hits.at(1).lineText.constData() == hits.last().lineText.constData());
    }
};

QTEST_MAIN(TestFileSearch)
#include "tst_filesearch.moc"
