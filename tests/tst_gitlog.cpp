// Tests de GitLog : lecture de la sortie de git log (parents, fusion, références, sujet
// vide ou avec séparateur, sortie vide), puis un vrai dépôt dans un dossier temporaire
// (branche, fusion, étiquette ; dépôt sans commit). Sautés si git n'est pas installé.

#include "git/GitLog.h"
#include "git/GitRepository.h"

#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

bool git(const QString &dir, const QStringList &args)
{
    QProcess p;
    p.setWorkingDirectory(dir);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("GIT_CONFIG_GLOBAL"), QStringLiteral("/dev/null"));
    env.insert(QStringLiteral("GIT_CONFIG_NOSYSTEM"), QStringLiteral("1"));
    p.setProcessEnvironment(env);
    p.start(QStringLiteral("git"), QStringList{QStringLiteral("-c"), QStringLiteral("user.name=Test"),
                                               QStringLiteral("-c"), QStringLiteral("user.email=test@example.invalid")}
                                       + args);
    return p.waitForFinished(10000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

bool commitFile(const QString &dir, const QString &name, const QString &message)
{
    QFile f(dir + QLatin1Char('/') + name);
    if (!f.open(QIODevice::Append))
        return false;
    f.write(message.toUtf8() + '\n');
    f.close();
    return git(dir, {QStringLiteral("add"), name})
           && git(dir, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-m"), message});
}

} // namespace

class TestGitLog : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void lecture()
    {
        const QByteArray out = QByteArrayLiteral(
            "aaa\x1f" "bbb ccc\x1f" "Zoé\x1f" "1700000000\x1f" "HEAD -> refs/heads/main, tag: refs/tags/v1\x1f" "Fusion\0"
            "\nbbb\x1f" "\x1f" "Bob\x1f" "1600000000\x1f" "\x1f" "\0");
        const QList<GitLog::Commit> commits = GitLog::parse(out);
        QCOMPARE(commits.size(), 2);
        QCOMPARE(commits.at(0).oid, QStringLiteral("aaa"));
        QCOMPARE(commits.at(0).parents, (QStringList{QStringLiteral("bbb"), QStringLiteral("ccc")}));
        QCOMPARE(commits.at(0).author, QStringLiteral("Zoé"));
        QCOMPARE(commits.at(0).time, 1700000000);
        QCOMPARE(commits.at(0).refs,
                 (QStringList{QStringLiteral("HEAD -> refs/heads/main"), QStringLiteral("tag: refs/tags/v1")}));
        QCOMPARE(commits.at(0).subject, QStringLiteral("Fusion"));
        // Saut de ligne avant l'oid, racine sans parent, sujet vide.
        QCOMPARE(commits.at(1).oid, QStringLiteral("bbb"));
        QVERIFY(commits.at(1).parents.isEmpty());
        QVERIFY(commits.at(1).refs.isEmpty());
        QVERIFY(commits.at(1).subject.isEmpty());
    }

    void sujetAvecSeparateur()
    {
        const auto commits = GitLog::parse(QByteArrayLiteral("a\x1f\x1fX\x1f" "1\x1f\x1f" "un\x1f" "deux"));
        QCOMPARE(commits.size(), 1);
        QCOMPARE(commits.at(0).subject, QStringLiteral("un\x1f" "deux"));
    }

    void sortieVide()
    {
        QVERIFY(GitLog::parse({}).isEmpty());
        QVERIFY(GitLog::parse(QByteArrayLiteral("\n")).isEmpty());
        QVERIFY(GitLog::parse(QByteArrayLiteral("pas un commit")).isEmpty());
    }

    void arguments()
    {
        const QStringList args = GitLog::arguments(10);
        QVERIFY(args.contains(QStringLiteral("--no-optional-locks")));
        QVERIFY(args.contains(QStringLiteral("--all")));
        QVERIFY(args.contains(QStringLiteral("--decorate=full")));
        QVERIFY(args.contains(QStringLiteral("--max-count=10")));
    }

    void vraiDepot()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir dir;
        const QString d = dir.path();
        QVERIFY(git(d, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")}));
        QVERIFY(commitFile(d, QStringLiteral("a.txt"), QStringLiteral("premier")));
        QVERIFY(git(d, {QStringLiteral("checkout"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("dev")}));
        QVERIFY(commitFile(d, QStringLiteral("b.txt"), QStringLiteral("sur dev")));
        QVERIFY(git(d, {QStringLiteral("checkout"), QStringLiteral("-q"), QStringLiteral("main")}));
        QVERIFY(commitFile(d, QStringLiteral("a.txt"), QStringLiteral("sur main")));
        QVERIFY(git(d, {QStringLiteral("merge"), QStringLiteral("-q"), QStringLiteral("--no-edit"), QStringLiteral("dev")}));
        QVERIFY(git(d, {QStringLiteral("tag"), QStringLiteral("v1")}));

        GitLog log;
        QSignalSpy loaded(&log, &GitLog::loaded);
        log.setDir(d);
        QVERIFY(log.commits().isEmpty());   // rien avant reload()
        log.reload();
        QVERIFY(loaded.wait(10000));
        QCOMPARE(loaded.first().first().toBool(), true);
        QVERIFY2(log.error().isEmpty(), qPrintable(log.error()));
        const QList<GitLog::Commit> &commits = log.commits();
        QCOMPARE(commits.size(), 4);
        QCOMPARE(commits.first().parents.size(), 2);   // la fusion d'abord
        QVERIFY(commits.first().refs.contains(QStringLiteral("HEAD -> refs/heads/main")));
        QVERIFY(commits.first().refs.contains(QStringLiteral("tag: refs/tags/v1")));
        QCOMPARE(commits.last().subject, QStringLiteral("premier"));
        QVERIFY(commits.last().parents.isEmpty());

        // Relecture sans changement : signalée, mais pas comme un changement.
        loaded.clear();
        log.reload();
        QVERIFY(loaded.wait(10000));
        QCOMPARE(loaded.first().first().toBool(), false);

        // Deux relectures rapprochées : une seule fin signalée, avec le dernier commit.
        loaded.clear();
        log.reload();
        QVERIFY(commitFile(d, QStringLiteral("a.txt"), QStringLiteral("encore")));
        log.reload();
        QTRY_COMPARE_WITH_TIMEOUT(log.commits().size(), 5, 10000);
        QTRY_COMPARE(loaded.size(), 1);
        QCOMPARE(loaded.first().first().toBool(), true);

        // Plus de dépôt : historique vidé.
        loaded.clear();
        log.setDir({});
        QVERIFY(log.commits().isEmpty());
        QCOMPARE(loaded.size(), 1);
    }

    void depotSansCommit()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir dir;
        QVERIFY(git(dir.path(), {QStringLiteral("init"), QStringLiteral("-q")}));
        GitLog log;
        QSignalSpy loaded(&log, &GitLog::loaded);
        log.setDir(dir.path());
        log.reload();
        QVERIFY(loaded.wait(10000));
        QVERIFY(log.commits().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestGitLog)
#include "tst_gitlog.moc"
