// Tests de GitBranches : lecture de `git for-each-ref` (branche actuelle, amont, distantes,
// origin/HEAD et distantes suivies écartées), arguments de `git switch`, message d'erreur,
// puis liste, changement et création sur un vrai dépôt temporaire (sautés sans git).

#include "git/GitBranches.h"
#include "git/GitRepository.h"

#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

using Branch = GitBranches::Branch;

// Commande git dans dir, sans dépendre de la config de l'utilisateur (environnement du test).
bool git(const QString &dir, const QStringList &args, QByteArray *out = nullptr)
{
    QProcess p;
    p.setWorkingDirectory(dir);
    p.start(QStringLiteral("git"), QStringList{QStringLiteral("-c"), QStringLiteral("user.name=Test"),
                                               QStringLiteral("-c"), QStringLiteral("user.email=test@example.invalid")}
                                       + args);
    const bool ok = p.waitForFinished(10000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
    if (out)
        *out = p.readAllStandardOutput().trimmed();
    return ok;
}

QString currentBranch(const QString &dir)
{
    QByteArray out;
    git(dir, {QStringLiteral("branch"), QStringLiteral("--show-current")}, &out);
    return QString::fromUtf8(out);
}

} // namespace

class TestGitBranches : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_tmp;
    QString m_dir;

private Q_SLOTS:
    void initTestCase()
    {
        // Aussi pour les commandes lancées par GitBranches.
        qputenv("GIT_CONFIG_GLOBAL", "/dev/null");
        qputenv("GIT_CONFIG_NOSYSTEM", "1");
    }

    void lecture()
    {
        const QByteArray out = QByteArray(" \0refs/heads/dev\0\n", 18)
                               + QByteArray("*\0refs/heads/main\0origin/main\n", 30)
                               + QByteArray(" \0refs/remotes/origin/HEAD\0\n", 28)
                               + QByteArray(" \0refs/remotes/origin/main\0\n", 28)
                               + QByteArray(" \0refs/remotes/origin/fonctionnalité\0\n", 39);
        const QList<Branch> branches = GitBranches::parse(out);
        QCOMPARE(branches.size(), 3);
        QCOMPARE(branches.at(0), (Branch{QStringLiteral("dev"), false, false, QString()}));
        QCOMPARE(branches.at(1), (Branch{QStringLiteral("main"), false, true, QStringLiteral("origin/main")}));
        QCOMPARE(branches.at(2), (Branch{QStringLiteral("origin/fonctionnalité"), true, false, QString()}));
        QVERIFY(GitBranches::parse(QByteArray()).isEmpty());
    }

    void arguments()
    {
        QVERIFY(GitBranches::listArguments().contains(QStringLiteral("for-each-ref")));
        const QStringList local = GitBranches::switchArguments({QStringLiteral("dev"), false, false, {}});
        QCOMPARE(local.mid(local.indexOf(QStringLiteral("switch"))), (QStringList{"switch", "-q", "--end-of-options", "dev"}));
        const QStringList remote = GitBranches::switchArguments({QStringLiteral("origin/x"), true, false, {}});
        QCOMPARE(remote.mid(remote.indexOf(QStringLiteral("switch"))), (QStringList{"switch", "-q", "--track", "--end-of-options", "origin/x"}));
        const QStringList create = GitBranches::createArguments(QStringLiteral("neuve"));
        QCOMPARE(create.mid(create.indexOf(QStringLiteral("switch"))), (QStringList{"switch", "-q", "-c", "neuve"}));
    }

    void messageErreur()
    {
        QCOMPARE(GitBranches::errorMessage("error: Your local changes would be overwritten\n\ta.txt\nAborting\n"),
                 QStringLiteral("Your local changes would be overwritten"));
        QCOMPARE(GitBranches::errorMessage("fatal: invalid reference: x\n"), QStringLiteral("invalid reference: x"));
        QVERIFY(!GitBranches::errorMessage("").isEmpty());
    }

    void vraiDepot()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QVERIFY(m_tmp.isValid());
        m_dir = m_tmp.path();
        QVERIFY(git(m_dir, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")}));
        QVERIFY(git(m_dir, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("--allow-empty"),
                            QStringLiteral("-m"), QStringLiteral("un")}));
        QVERIFY(git(m_dir, {QStringLiteral("branch"), QStringLiteral("dev")}));

        GitBranches branches;
        branches.setDir(m_dir);
        QSignalSpy listed(&branches, &GitBranches::listed);
        branches.list();
        QVERIFY(listed.wait(10000));
        const auto list = listed.at(0).at(0).value<QList<Branch>>();
        QCOMPARE(list.size(), 2);
        QCOMPARE(list.at(0).name, QStringLiteral("dev"));
        QVERIFY(!list.at(0).current);
        QVERIFY(list.at(1).current);

        QSignalSpy switched(&branches, &GitBranches::switched);
        branches.switchTo(list.at(0));
        QVERIFY(switched.wait(10000));
        QCOMPARE(switched.at(0).at(0).toBool(), true);
        QCOMPARE(currentBranch(m_dir), QStringLiteral("dev"));

        branches.create(QStringLiteral("neuve"));
        QVERIFY(switched.wait(10000));
        QCOMPARE(switched.at(1).at(0).toBool(), true);
        QCOMPARE(currentBranch(m_dir), QStringLiteral("neuve"));

        // Nom refusé par git : message, branche inchangée.
        branches.create(QStringLiteral("nom invalide"));
        QVERIFY(switched.wait(10000));
        QCOMPARE(switched.at(2).at(0).toBool(), false);
        QVERIFY(!switched.at(2).at(1).toString().isEmpty());
        QCOMPARE(currentBranch(m_dir), QStringLiteral("neuve"));
    }
};

QTEST_GUILESS_MAIN(TestGitBranches)
#include "tst_gitbranches.moc"
