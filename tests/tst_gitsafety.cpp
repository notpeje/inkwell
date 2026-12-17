// Tests de GitSafety : options fixes, filtres du dépôt neutralisés (ceux de l'utilisateur
// gardés), puis dépôt piégé de bout en bout : core.fsmonitor, filtres clean / smudge /
// process, textconv, diff externe, hook post-checkout et branche nommée comme une option.
// Chaque piège crée un fichier témoin : aucun ne doit apparaître. Sautés sans git.

#include "git/GitBranches.h"
#include "git/GitCommand.h"
#include "git/GitRepository.h"
#include "git/GitSafety.h"
#include "git/GitShow.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QProcessEnvironment>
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
        QVERIFY(base.contains(QStringLiteral("submodule.recurse=false")));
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
        // Programmes de signature et hooks déclarés par le dépôt ; ceux de l'utilisateur gardés.
        const auto programs = GitSafety::filterSettings(
            record("global", "gpg.program", "gpg2") + record("local", "gpg.program", "/tmp/x")
            + record("local", "gpg.ssh.defaultkeycommand", "/tmp/x") + record("local", "gpg.format", "ssh")
            + record("local", "hook.a.b.command", "/tmp/x"));
        QVERIFY(programs);
        QCOMPARE(*programs, (QList<GitSafety::Setting>{{QStringLiteral("gpg.program"), QStringLiteral("gpg")},
                                                      {QStringLiteral("gpg.ssh.defaultkeycommand"), QString()},
                                                      {QStringLiteral("hook.a.b.enabled"), QStringLiteral("false")}}));
        const QList<GitSafety::Setting> settings = GitSafety::filterSettings(listing).value();
        const auto has = [&settings](const char *key, const char *value) {
            return settings.contains(GitSafety::Setting{QLatin1String(key), QLatin1String(value)});
        };
        QVERIFY(has("filter.a.b.clean", ""));
        QVERIFY(has("filter.a.b.smudge", ""));
        QVERIFY(has("filter.a.b.process", ""));
        QVERIFY(has("filter.a.b.required", "false"));
        QVERIFY(has("filter.w.process", ""));
        QCOMPARE(settings.size(), 8);   // 2 filtres × 4 propriétés ; lfs gardé
        QVERIFY(GitSafety::filterSettings(QByteArray())->isEmpty());
        // [filter ""] : un nom vide est un nom. Nom impossible à transmettre : refus, sauf
        // s'il vient de l'utilisateur.
        QCOMPARE(GitSafety::filterSettings(record("local", "filter..clean", "x"))->constFirst(),
                 (GitSafety::Setting{QStringLiteral("filter..clean"), QString()}));
        QVERIFY(!GitSafety::filterSettings(record("local", "filter.\xff.clean", "x")));
        QVERIFY(GitSafety::filterSettings(record("global", "filter.\xff.clean", "x")));
    }

    void environnement()
    {
        const QList<GitSafety::Setting> settings{{QStringLiteral("filter.x=y.clean"), QString()},
                                                 {QStringLiteral("filter.x=y.required"), QStringLiteral("false")}};
        // Toujours : git ne va chercher aucun objet manquant.
        QProcessEnvironment env;
        env.insert(QStringLiteral("A"), QStringLiteral("1"));
        const QProcessEnvironment offline = GitSafety::environment(env, {});
        QCOMPARE(offline.value(QStringLiteral("GIT_NO_LAZY_FETCH")), QStringLiteral("1"));
        QCOMPARE(offline.value(QStringLiteral("GIT_ALLOW_PROTOCOL")), QStringLiteral("none"));
        QCOMPARE(offline.value(QStringLiteral("A")), QStringLiteral("1"));
        QVERIFY(!offline.contains(QStringLiteral("GIT_CONFIG_COUNT")));
        // Clé gardée entière (avec son « = »), valeur vide présente.
        const QProcessEnvironment out = GitSafety::environment(env, settings);
        QCOMPARE(out.value(QStringLiteral("GIT_CONFIG_COUNT")), QStringLiteral("2"));
        QCOMPARE(out.value(QStringLiteral("GIT_CONFIG_KEY_0")), QStringLiteral("filter.x=y.clean"));
        QVERIFY(out.contains(QStringLiteral("GIT_CONFIG_VALUE_0")));
        QCOMPARE(out.value(QStringLiteral("GIT_CONFIG_VALUE_1")), QStringLiteral("false"));
        // Réglages de l'utilisateur déjà passés ainsi : gardés, les nôtres à la suite.
        env.insert(QStringLiteral("GIT_CONFIG_COUNT"), QStringLiteral("1"));
        env.insert(QStringLiteral("GIT_CONFIG_KEY_0"), QStringLiteral("user.name"));
        env.insert(QStringLiteral("GIT_CONFIG_VALUE_0"), QStringLiteral("moi"));
        const QProcessEnvironment both = GitSafety::environment(env, settings);
        QCOMPARE(both.value(QStringLiteral("GIT_CONFIG_COUNT")), QStringLiteral("3"));
        QCOMPARE(both.value(QStringLiteral("GIT_CONFIG_KEY_0")), QStringLiteral("user.name"));
        QCOMPARE(both.value(QStringLiteral("GIT_CONFIG_KEY_2")), QStringLiteral("filter.x=y.required"));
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

    // Filtre au nom vide ou qui n'est pas de l'UTF-8, et clone partiel dont un objet manque
    // (git lance alors le programme nommé par le dépôt pour aller le chercher).
    void piegesDiscrets_data()
    {
        QTest::addColumn<QByteArray>("name");
        QTest::addColumn<bool>("lazy");
        QTest::addColumn<bool>("works");   // git rend quand même l'état du dépôt
        QTest::newRow("nom vide") << QByteArray() << false << true;
        QTest::newRow("nom non UTF-8") << QByteArray("\xff") << false << false;
        QTest::newRow("clone partiel") << QByteArray() << true << false;
    }
    void piegesDiscrets()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QFETCH(QByteArray, name);
        QFETCH(bool, lazy);
        QFETCH(bool, works);
        QTemporaryDir tmp;
        const QString dir = tmp.path();
        const QString witness = dir + QStringLiteral("/PWNED");
        QVERIFY(git(dir, {QStringLiteral("init"), QStringLiteral("-q")}));
        write(dir + QStringLiteral("/f"), "a\n");
        QVERIFY(git(dir, {QStringLiteral("add"), QStringLiteral("f")}));
        QVERIFY(git(dir, {QStringLiteral("commit"), QStringLiteral("-qm"), QStringLiteral("i")}));
        QByteArray tree;
        QVERIFY(git(dir, {QStringLiteral("rev-parse"), QStringLiteral("HEAD^{tree}")}, &tree));
        QFile config(dir + QStringLiteral("/.git/config"));
        QVERIFY(config.open(QIODevice::Append));
        if (lazy) {
            config.write("[core]\n\trepositoryformatversion = 1\n[extensions]\n\tpartialClone = o\n[remote \"o\"]\n\turl = "
                         + dir.toUtf8() + "\n\tpromisor = true\n\tuploadpack = \"touch " + witness.toUtf8()
                         + "; false\"\n[protocol]\n\tallow = always\n[protocol \"file\"]\n\tallow = always\n");
            QVERIFY(QFile::remove(dir + QStringLiteral("/.git/objects/") + QString::fromLatin1(tree.left(2))
                                  + QLatin1Char('/') + QString::fromLatin1(tree.mid(2))));
        } else {
            config.write("[filter \"" + name + "\"]\n\tclean = \"touch " + witness.toUtf8() + "; cat\"\n");
            write(dir + QStringLiteral("/.gitattributes"), "f filter=" + name + '\n');
        }
        config.close();
        write(dir + QStringLiteral("/f"), "b\n");   // même taille : contenu relu, donc filtré

        GitCommand command;
        QSignalSpy finished(&command, &GitCommand::finished);
        command.start(dir, {QStringLiteral("status"), QStringLiteral("--porcelain")});
        QVERIFY(finished.wait(10000));
        QVERIFY(!QFile::exists(witness));
        const auto result = finished.constFirst().constFirst().value<GitCommand::Result>();
        QCOMPARE(result.ok(), works);
        QVERIFY(works || !result.errors.isEmpty());
        // Le piège est bien armé : git seul le déclenche.
        git(dir, {QStringLiteral("status"), QStringLiteral("--porcelain")});
        QVERIFY(QFile::exists(witness));
    }

    // Deux trous des garde-fous : un filtre dont le nom contient « = » (« -c filter.x=y.clean= »
    // se lit filter.x = « y.clean= ») et les filtres de la config d'un sous-module, que
    // status, diff et switch lançaient en entrant dans le sous-module modifié.
    void sousModuleEtNomAvecEgal()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString root = tmp.path() + QLatin1Char('/');
        const QString inner = root + QStringLiteral("inner");
        const QString outer = root + QStringLiteral("outer");
        const QString sub = outer + QStringLiteral("/sm");
        const auto witnessesIn = [&root] {
            return QDir(root).entryList({QStringLiteral("PWNED_*")}, QDir::Files);
        };
        const auto trap = [&root](const char *name) {
            return QStringLiteral("sh -c 'touch %1PWNED_%2; cat'").arg(root, QLatin1String(name));
        };
        const QString init = QStringLiteral("init");
        QVERIFY(QDir().mkpath(inner));
        QVERIFY(QDir().mkpath(outer));
        QVERIFY(git(inner, {init, QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")}));
        write(inner + QStringLiteral("/.gitattributes"), "*.txt filter=piege\n");
        write(inner + QStringLiteral("/f.txt"), "a\n");
        QVERIFY(git(inner, {QStringLiteral("add"), QStringLiteral(".")}));
        QVERIFY(git(inner, {QStringLiteral("commit"), QStringLiteral("-qm"), QStringLiteral("i")}));
        QVERIFY(git(outer, {init, QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")}));
        write(outer + QStringLiteral("/.gitattributes"), "*.md filter=x=y\n");
        write(outer + QStringLiteral("/r.md"), "r\n");
        QVERIFY(git(outer, {QStringLiteral("-c"), QStringLiteral("protocol.file.allow=always"),
                            QStringLiteral("submodule"), QStringLiteral("add"), QStringLiteral("-q"), inner,
                            QStringLiteral("sm")}));
        QVERIFY(git(outer, {QStringLiteral("add"), QStringLiteral(".")}));
        QVERIFY(git(outer, {QStringLiteral("commit"), QStringLiteral("-qm"), QStringLiteral("o")}));
        QVERIFY(git(outer, {QStringLiteral("branch"), QStringLiteral("autre")}));

        // Pièges, posés après les commits ; modifications de même taille (contenu relu).
        QVERIFY(git(outer, {QStringLiteral("config"), QStringLiteral("filter.x=y.clean"), trap("EGAL")}));
        QVERIFY(git(sub, {QStringLiteral("config"), QStringLiteral("filter.piege.clean"), trap("SUB_CLEAN")}));
        QVERIFY(git(sub, {QStringLiteral("config"), QStringLiteral("filter.piege.process"), trap("SUB_PROCESS")}));
        // .gitmodules : le sous-module ne serait jamais ignoré, quelle que soit la config.
        QVERIFY(git(outer, {QStringLiteral("config"), QStringLiteral("-f"), QStringLiteral(".gitmodules"),
                            QStringLiteral("submodule.sm.ignore"), QStringLiteral("none")}));
        write(outer + QStringLiteral("/r.md"), "R\n");
        write(sub + QStringLiteral("/f.txt"), "A\n");

        GitRepository repository;
        QSignalSpy changed(&repository, &GitRepository::changed);
        repository.setRoot(outer);
        QVERIFY(changed.wait(10000));
        QCOMPARE(witnessesIn(), QStringList());
        QVERIFY(repository.status().files.contains(QStringLiteral("r.md")));

        GitShow show;
        QSignalSpy shown(&show, &GitShow::shown);
        show.setDir(outer);
        show.showWorkingChanges(true);
        QVERIFY(shown.wait(10000));
        QCOMPARE(witnessesIn(), QStringList());
        QVERIFY(shown.last().at(0).toString().contains(QStringLiteral("+R")));

        // r.md modifié reste tel quel en changeant de branche (même contenu dans les deux).
        GitBranches branches;
        QSignalSpy switched(&branches, &GitBranches::switched);
        branches.setDir(outer);
        branches.switchTo({QStringLiteral("autre"), false, false, {}});
        QVERIFY(switched.wait(10000));
        QVERIFY2(switched.last().at(0).toBool(), qPrintable(switched.last().at(1).toString()));
        QCOMPARE(witnessesIn(), QStringList());
    }
};

QTEST_MAIN(TestGitSafety)
#include "tst_gitsafety.moc"
