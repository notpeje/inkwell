// Tests de GitSafety : options fixes, filtres du dépôt neutralisés (ceux de l'utilisateur
// gardés), puis dépôt piégé de bout en bout : core.fsmonitor, filtres clean / smudge /
// process, textconv, diff externe, hook post-checkout et branche nommée comme une option.
// Chaque piège crée un fichier témoin : aucun ne doit apparaître. Sautés sans git.

#include "git/GitBranches.h"
#include "git/GitRepository.h"
#include "git/GitSafety.h"
#include "git/GitShow.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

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

void write(const QString &path, const QByteArray &bytes, bool executable = false)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
    f.close();
    if (executable)
        f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
}

} // namespace

class TestGitSafety : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_tmp;
    QString m_dir;

    // Témoins créés par les pièges.
    QStringList witnesses() const
    {
        return QDir(m_dir).entryList({QStringLiteral("PWNED_*")}, QDir::Files);
    }

private Q_SLOTS:
    void initTestCase()
    {
        // Aussi pour les commandes lancées par les classes testées.
        qputenv("GIT_CONFIG_GLOBAL", "/dev/null");
        qputenv("GIT_CONFIG_NOSYSTEM", "1");
    }

    void optionsFixes()
    {
        const QStringList base = GitSafety::baseOptions();
        QVERIFY(base.contains(QStringLiteral("core.fsmonitor=false")));
        QVERIFY(base.contains(QStringLiteral("core.hooksPath=/dev/null")));
        QCOMPARE(GitSafety::options(QString()), base);
    }

    void filtresDuDepot()
    {
        // Sortie de git config -z --show-scope : portée \0 clé \n valeur \0.
        const auto record = [](const QByteArray &scope, const QByteArray &key, const QByteArray &value) {
            return scope + '\0' + key + '\n' + value + '\0';
        };
        const QByteArray listing = record("global", "filter.lfs.clean", "git-lfs clean -- %f")
                                   + record("local", "filter.a.b.clean", "x")
                                   + record("local", "filter.a.b.smudge", "y")
                                   + record("worktree", "filter.w.process", "z");
        const QStringList options = GitSafety::filterOptions(listing);
        QVERIFY(options.contains(QStringLiteral("filter.a.b.clean=")));
        QVERIFY(options.contains(QStringLiteral("filter.a.b.smudge=")));
        QVERIFY(options.contains(QStringLiteral("filter.a.b.process=")));
        QVERIFY(options.contains(QStringLiteral("filter.a.b.required=false")));
        QVERIFY(options.contains(QStringLiteral("filter.w.process=")));
        QCOMPARE(options.size(), 16);   // 2 filtres × 4 propriétés × (-c, valeur) ; lfs gardé
        QVERIFY(GitSafety::filterOptions(QByteArray()).isEmpty());
    }

    void depotPiege()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QVERIFY(m_tmp.isValid());
        m_dir = m_tmp.path();
        const QString w = m_dir + QLatin1Char('/');
        QVERIFY(git(m_dir, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")}));
        write(w + QStringLiteral(".gitattributes"), "*.txt diff=piege filter=piege\n");
        write(w + QStringLiteral("f.txt"), "a\n");
        QVERIFY(git(m_dir, {QStringLiteral("add"), QStringLiteral(".")}));
        QVERIFY(git(m_dir, {QStringLiteral("commit"), QStringLiteral("-qm"), QStringLiteral("init")}));
        QVERIFY(git(m_dir, {QStringLiteral("branch"), QStringLiteral("autre")}));
        QByteArray oid;
        QVERIFY(git(m_dir, {QStringLiteral("rev-parse"), QStringLiteral("HEAD")}, &oid));
        // Branche nommée comme une option, écrite à la main (git ne la créerait pas).
        write(w + QStringLiteral(".git/refs/heads/--detach"), oid + '\n');

        // Pièges, posés après le commit.
        const auto touch = [&w](const char *name) {
            return QStringLiteral("sh -c 'touch %1PWNED_%2; cat'").arg(w, QLatin1String(name));
        };
        const QList<QPair<QString, QString>> config = {
            {QStringLiteral("core.fsmonitor"), QStringLiteral("sh -c 'touch %1PWNED_FSMONITOR; false'").arg(w)},
            {QStringLiteral("filter.piege.clean"), touch("CLEAN")},
            {QStringLiteral("filter.piege.smudge"), touch("SMUDGE")},
            {QStringLiteral("filter.piege.process"), touch("PROCESS")},
            {QStringLiteral("filter.piege.required"), QStringLiteral("true")},
            {QStringLiteral("diff.piege.textconv"), touch("TEXTCONV")},
            {QStringLiteral("diff.piege.command"), touch("COMMAND")},
            {QStringLiteral("diff.external"), touch("EXTERNAL")},
        };
        for (const auto &[key, value] : config)
            QVERIFY(git(m_dir, {QStringLiteral("config"), key, value}));
        QVERIFY(QDir(m_dir).mkpath(QStringLiteral(".git/hooks")));
        write(w + QStringLiteral(".git/hooks/post-checkout"), "#!/bin/sh\ntouch \"$(pwd)/PWNED_HOOK\"\n", true);
        write(w + QStringLiteral("f.txt"), "a\nb\n");   // modification : diff et status lisent le fichier

        // Ouverture : status.
        GitRepository repository;
        QSignalSpy changed(&repository, &GitRepository::changed);
        repository.setRoot(m_dir);
        QVERIFY(changed.wait(10000));
        QCOMPARE(witnesses(), QStringList());
        QVERIFY(repository.isRepository());
        QVERIFY(repository.status().files.contains(QStringLiteral("f.txt")));

        // Graphe : modifications en cours, puis le commit.
        GitShow show;
        QSignalSpy shown(&show, &GitShow::shown);
        show.setDir(m_dir);
        show.showWorkingChanges(true);
        QVERIFY(shown.wait(10000));
        QCOMPARE(witnesses(), QStringList());
        QVERIFY(shown.last().at(0).toString().contains(QStringLiteral("+b")));
        show.showCommit(QString::fromUtf8(oid));
        QVERIFY(shown.wait(10000));

        // Changement de branche : ni hook ni filtre ; la branche « --detach » est un nom.
        write(w + QStringLiteral("f.txt"), "a\n");
        GitBranches branches;
        QSignalSpy switched(&branches, &GitBranches::switched);
        branches.setDir(m_dir);
        branches.switchTo({QStringLiteral("autre"), false, false, {}});
        QVERIFY(switched.wait(10000));
        QVERIFY2(switched.last().at(0).toBool(), qPrintable(switched.last().at(1).toString()));
        branches.switchTo({QStringLiteral("--detach"), false, false, {}});
        QVERIFY(switched.wait(10000));
        // HEAD reste une branche : « --detach » n'a pas été lu comme une option.
        QVERIFY(git(m_dir, {QStringLiteral("symbolic-ref"), QStringLiteral("-q"), QStringLiteral("HEAD")}));

        QCOMPARE(witnesses(), QStringList());
    }
};

QTEST_MAIN(TestGitSafety)
#include "tst_gitsafety.moc"
