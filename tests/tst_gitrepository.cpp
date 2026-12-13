// Tests de GitRepository : lecture de `git status --porcelain=v2 --branch -z` (branche,
// HEAD détaché, premier commit, avance / retard, fichiers modifiés, renommés, en conflit,
// non suivis, chemins avec espaces), puis un vrai dépôt dans un dossier temporaire
// (branche, changement de branche suivi, fichier modifié), et l'indicateur de la barre
// d'état. Les tests avec git sont sautés s'il n'est pas installé.

#include "git/GitRepository.h"
#include "ui/GitBranchIndicator.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

using Status = GitRepository::Status;
using FileStatus = GitRepository::FileStatus;

// Commande git dans dir, sans dépendre de la config de l'utilisateur.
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

void writeFile(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

} // namespace

class TestGitRepository : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void brancheEtAmont()
    {
        const Status s = GitRepository::parse(QByteArrayLiteral(
            "# branch.oid 1234567890abcdef\0# branch.head main\0"
            "# branch.upstream origin/main\0# branch.ab +2 -3\0"));
        QCOMPARE(s.oid, QStringLiteral("1234567890abcdef"));
        QCOMPARE(s.branch, QStringLiteral("main"));
        QCOMPARE(s.upstream, QStringLiteral("origin/main"));
        QCOMPARE(s.ahead, 2);
        QCOMPARE(s.behind, 3);
        QVERIFY(s.files.isEmpty());
    }

    void detacheEtPremierCommit()
    {
        Status s = GitRepository::parse(QByteArrayLiteral("# branch.oid abcdef0123\0# branch.head (detached)\0"));
        QVERIFY(s.branch.isEmpty());
        QCOMPARE(s.oid, QStringLiteral("abcdef0123"));
        QVERIFY(s.upstream.isEmpty());
        QCOMPARE(s.ahead, 0);

        s = GitRepository::parse(QByteArrayLiteral("# branch.oid (initial)\0# branch.head main\0"));
        QVERIFY(s.oid.isEmpty());
        QCOMPARE(s.branch, QStringLiteral("main"));
    }

    void fichiers()
    {
        const QByteArray out = QByteArrayLiteral(
            "# branch.oid abc\0# branch.head main\0"
            "1 .M N... 100644 100644 100644 aaa aaa src/a.cpp\0"
            "1 A. N... 000000 100644 100644 000 bbb dossier avec espaces/b c.txt\0"
            "2 R. N... 100644 100644 100644 ccc ccc R100 nouveau.txt\0ancien.txt\0"
            "u UU N... 100644 100644 100644 100644 d1 d2 d3 conflit.txt\0"
            "? neuf.txt\0"
            "! build/\0");
        const Status s = GitRepository::parse(out);
        QCOMPARE(s.files.size(), 6);
        QCOMPARE(s.files.value(QStringLiteral("src/a.cpp")), (FileStatus{'.', 'M'}));
        QCOMPARE(s.files.value(QStringLiteral("dossier avec espaces/b c.txt")), (FileStatus{'A', '.'}));
        QCOMPARE(s.files.value(QStringLiteral("nouveau.txt")), (FileStatus{'R', '.'}));
        QVERIFY(!s.files.contains(QStringLiteral("ancien.txt")));
        QCOMPARE(s.files.value(QStringLiteral("conflit.txt")), (FileStatus{'U', 'U'}));
        QCOMPARE(s.files.value(QStringLiteral("neuf.txt")), (FileStatus{'?', '?'}));
        QCOMPARE(s.files.value(QStringLiteral("build/")), (FileStatus{'!', '!'}));
    }

    void libelle()
    {
        QCOMPARE(GitBranchIndicator::label(QStringLiteral("main"), 0, 0), QStringLiteral("⎇ main"));
        QCOMPARE(GitBranchIndicator::label(QStringLiteral("dev"), 1, 2), QStringLiteral("⎇ dev ↑1 ↓2"));
        QCOMPARE(GitBranchIndicator::label(QStringLiteral("dev"), 0, 4), QStringLiteral("⎇ dev ↓4"));
    }

    void horsDepot()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir tmp;
        GitRepository repo;
        QSignalSpy spy(&repo, &GitRepository::changed);
        repo.setRoot(tmp.path());
        QTest::qWait(500);
        if (repo.isRepository())
            QSKIP("dossier temporaire dans un dépôt Git");
        QCOMPARE(spy.count(), 0);
        QVERIFY(!repo.hasStatus());
    }

    void vraiDepot()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir tmp;
        const QString dir = tmp.path();
        QVERIFY(git(dir, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")}));
        writeFile(dir + QStringLiteral("/a.txt"), "un\n");
        QVERIFY(git(dir, {QStringLiteral("add"), QStringLiteral("a.txt")}));
        QVERIFY(git(dir, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-m"), QStringLiteral("un")}));
        QVERIFY(QDir(dir).mkdir(QStringLiteral("sous")));

        GitRepository repo;
        GitBranchIndicator indicator;
        indicator.setRepository(&repo);
        repo.setRoot(dir + QStringLiteral("/sous"));   // un sous-dossier du dépôt suffit
        QTRY_VERIFY(repo.hasStatus());
        QCOMPARE(repo.topLevel(), QDir(dir).canonicalPath());
        QCOMPARE(repo.headName(), QStringLiteral("main"));
        QVERIFY(repo.status().files.isEmpty());
        QCOMPARE(indicator.text(), QStringLiteral("⎇ main"));
        QVERIFY(!indicator.isHidden());

        // Changement de branche fait ailleurs (terminal) : suivi par la surveillance de .git.
        QVERIFY(git(dir, {QStringLiteral("switch"), QStringLiteral("-q"), QStringLiteral("-c"), QStringLiteral("dev")}));
        QTRY_COMPARE_WITH_TIMEOUT(repo.headName(), QStringLiteral("dev"), 5000);
        QTRY_COMPARE(indicator.text(), QStringLiteral("⎇ dev"));

        // Fichier modifié : vu à la relecture demandée (enregistrement, fenêtre réactivée).
        writeFile(dir + QStringLiteral("/a.txt"), "deux\n");
        writeFile(dir + QStringLiteral("/b.txt"), "neuf\n");
        repo.refresh();
        QTRY_COMPARE(repo.status().files.size(), 2);
        QCOMPARE(repo.status().files.value(QStringLiteral("a.txt")), (FileStatus{'.', 'M'}));
        QCOMPARE(repo.status().files.value(QStringLiteral("b.txt")), (FileStatus{'?', '?'}));

        // Autre dossier hors dépôt : état vidé, indicateur masqué.
        QTemporaryDir outside;
        repo.setRoot(outside.path());
        QVERIFY(!repo.isRepository());
        QVERIFY(indicator.isHidden());
    }

    void headDetache()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir tmp;
        const QString dir = tmp.path();
        QVERIFY(git(dir, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")}));
        QVERIFY(git(dir, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("--allow-empty"),
                          QStringLiteral("-m"), QStringLiteral("vide")}));
        QVERIFY(git(dir, {QStringLiteral("switch"), QStringLiteral("-q"), QStringLiteral("--detach")}));
        GitRepository repo;
        repo.setRoot(dir);
        QTRY_VERIFY(repo.hasStatus());
        QVERIFY(repo.status().branch.isEmpty());
        QCOMPARE(repo.headName().size(), 7);
        QVERIFY(repo.status().oid.startsWith(repo.headName()));
    }
};

QTEST_MAIN(TestGitRepository)
#include "tst_gitrepository.moc"
