// Tests de GitCommand : commande lancée sans bloquer, résultat (sortie, erreur, code),
// git introuvable, abandon sans signal, sortie coupée à la dernière ligne entière, et
// config relue à chaque commande (un filtre ajouté entre deux commandes est neutralisé).
// Sautés sans git.

#include "git/GitCommand.h"
#include "git/GitRepository.h"

#include <QDir>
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
    p.start(QStringLiteral("git"), QStringList{QStringLiteral("-c"), QStringLiteral("user.name=Test"),
                                               QStringLiteral("-c"), QStringLiteral("user.email=test@example.invalid")}
                                       + args);
    return p.waitForFinished(10000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

void write(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

GitCommand::Result run(GitCommand &command, const QString &dir, const QStringList &args, qsizetype max = 0)
{
    QSignalSpy finished(&command, &GitCommand::finished);
    command.start(dir, args, max);
    if (finished.isEmpty() && !finished.wait(10000))
        return {};
    return finished.last().at(0).value<GitCommand::Result>();
}

} // namespace

class TestGitCommand : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_tmp;
    QString m_dir;

private Q_SLOTS:
    void initTestCase()
    {
        qputenv("GIT_CONFIG_GLOBAL", "/dev/null");
        qputenv("GIT_CONFIG_NOSYSTEM", "1");
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QVERIFY(m_tmp.isValid());
        m_dir = m_tmp.path();
        QVERIFY(git(m_dir, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")}));
        QByteArray lines;
        for (int i = 0; i < 1000; ++i)
            lines += "ligne " + QByteArray::number(i) + '\n';
        write(m_dir + QStringLiteral("/long.txt"), lines);
        QVERIFY(git(m_dir, {QStringLiteral("add"), QStringLiteral(".")}));
        QVERIFY(git(m_dir, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-m"), QStringLiteral("un")}));
    }

    // start() rend la main tout de suite : rien n'est attendu dans la boucle d'événements.
    void sansBloquer()
    {
        GitCommand command;
        QSignalSpy finished(&command, &GitCommand::finished);
        command.start(m_dir, {QStringLiteral("rev-parse"), QStringLiteral("--is-inside-work-tree")});
        QVERIFY(command.isRunning());
        QCOMPARE(finished.count(), 0);
        QVERIFY(finished.wait(10000));
        QVERIFY(!command.isRunning());
        const auto result = finished.last().at(0).value<GitCommand::Result>();
        QVERIFY(result.ok());
        QCOMPARE(result.output.trimmed(), QByteArray("true"));
        QVERIFY(!result.truncated);
    }

    void echecAvecMessage()
    {
        GitCommand command;
        const GitCommand::Result result = run(command, m_dir, {QStringLiteral("rev-parse"), QStringLiteral("inconnu")});
        QVERIFY(result.started);
        QVERIFY(result.exited);
        QVERIFY(result.exitCode != 0);
        QVERIFY(!result.ok());
        QVERIFY(!result.errors.isEmpty());
    }

    // Sans dossier, la commande ne démarre pas (même chemin que git introuvable).
    void sansDossier()
    {
        GitCommand command;
        const GitCommand::Result result = run(command, QString(), {QStringLiteral("status")});
        QVERIFY(!result.started);
        QVERIFY(!result.ok());
        QVERIFY(!command.isRunning());
    }

    void abandonSansSignal()
    {
        GitCommand command;
        QSignalSpy finished(&command, &GitCommand::finished);
        command.start(m_dir, {QStringLiteral("log")});
        command.stop();
        QVERIFY(!command.isRunning());
        QVERIFY(!finished.wait(500));
        // Une nouvelle commande abandonne aussi la précédente : un seul résultat.
        command.start(m_dir, {QStringLiteral("log")});
        command.start(m_dir, {QStringLiteral("rev-parse"), QStringLiteral("--is-inside-work-tree")});
        QVERIFY(finished.wait(10000));
        QVERIFY(!finished.wait(500));
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.last().at(0).value<GitCommand::Result>().output.trimmed(), QByteArray("true"));
    }

    void sortieCoupee()
    {
        GitCommand command;
        const GitCommand::Result result =
            run(command, m_dir, {QStringLiteral("show"), QStringLiteral("HEAD:long.txt")}, 100);
        QVERIFY(result.ok());
        QVERIFY(result.truncated);
        QVERIFY(result.output.size() <= 100);
        QVERIFY(result.output.endsWith('\n'));
        QVERIFY(result.output.startsWith("ligne 0\n"));
        const GitCommand::Result whole = run(command, m_dir, {QStringLiteral("show"), QStringLiteral("HEAD:long.txt")});
        QVERIFY(!whole.truncated);
        QVERIFY(whole.output.endsWith("ligne 999\n"));
    }

    // La config est relue à chaque commande : un filtre posé après une première commande
    // (inclusion changée par un switch, par exemple) est neutralisé lui aussi.
    void configRelue()
    {
        GitCommand command;
        QVERIFY(run(command, m_dir, {QStringLiteral("status"), QStringLiteral("--porcelain")}).ok());
        const QString witness = m_dir + QStringLiteral("/PWNED_FILTER");
        write(m_dir + QStringLiteral("/.gitattributes"), "*.txt filter=piege\n");
        QVERIFY(git(m_dir, {QStringLiteral("config"), QStringLiteral("filter.piege.clean"),
                            QStringLiteral("touch ") + witness + QStringLiteral("; cat")}));
        write(m_dir + QStringLiteral("/long.txt"), "autre\n");
        QVERIFY(run(command, m_dir, {QStringLiteral("diff"), QStringLiteral("--stat")}).ok());
        QVERIFY(!QFile::exists(witness));
    }
};

QTEST_GUILESS_MAIN(TestGitCommand)
#include "tst_gitcommand.moc"
