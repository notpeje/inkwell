// Tests de GitShow : arguments des commandes, fichiers non suivis, puis un vrai dépôt
// dans un dossier temporaire (commit, fusion vue depuis son premier parent, modifications
// en cours avec fichiers non suivis, dépôt sans commit, rien en cours, commit inconnu, une
// demande qui remplace la précédente). Sautés sans git.

#include "git/GitRepository.h"
#include "git/GitShow.h"

#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

QString run(const QString &dir, const QStringList &args, bool *ok = nullptr)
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
    const bool done = p.waitForFinished(10000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
    if (ok)
        *ok = done;
    return QString::fromUtf8(p.readAllStandardOutput()).trimmed();
}

bool git(const QString &dir, const QStringList &args)
{
    bool ok = false;
    run(dir, args, &ok);
    return ok;
}

void writeFile(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

// Texte de shown() après la demande faite par request.
template<typename Request>
QString shownText(GitShow &show, Request request)
{
    QSignalSpy spy(&show, &GitShow::shown);
    request();
    if (!spy.wait(10000))
        return QStringLiteral("(rien)");
    return spy.takeFirst().at(0).toString();
}

} // namespace

class TestGitShow : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void arguments()
    {
        const QStringList commit = GitShow::commitArguments(QStringLiteral("abc"));
        QVERIFY(commit.contains(QStringLiteral("show")));
        QVERIFY(commit.contains(QStringLiteral("--no-optional-locks")));
        QVERIFY(commit.contains(QStringLiteral("--diff-merges=first-parent")));
        // Dépôt piégé : ni diff externe ni textconv, et le hash jamais lu comme une option.
        QVERIFY(commit.contains(QStringLiteral("--no-ext-diff")));
        QVERIFY(commit.contains(QStringLiteral("--no-textconv")));
        QVERIFY(GitShow::workingArguments(true).contains(QStringLiteral("--no-textconv")));
        QCOMPARE(commit.at(commit.size() - 3), QStringLiteral("--end-of-options"));
        QCOMPARE(commit.mid(commit.size() - 2), (QStringList{QStringLiteral("abc"), QStringLiteral("--")}));
        QVERIFY(GitShow::workingArguments(true).contains(QStringLiteral("HEAD")));
        QVERIFY(GitShow::workingArguments(false).contains(QStringLiteral("--cached")));
        QVERIFY(!GitShow::workingArguments(false).contains(QStringLiteral("HEAD")));
    }

    void nonSuivis()
    {
        QVERIFY(GitShow::untrackedText({}).isEmpty());
        QCOMPARE(GitShow::untrackedText(QByteArray("a.txt\0dossier/é b.txt\0", 23)),
                 QStringLiteral("Fichiers non suivis :\n    a.txt\n    dossier/é b.txt\n"));
    }

    void depot()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir tmp;
        const QString d = tmp.path();
        QVERIFY(git(d, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")}));
        writeFile(d + QStringLiteral("/a.txt"), "un\n");
        QVERIFY(git(d, {QStringLiteral("add"), QStringLiteral("a.txt")}));

        GitShow show;
        show.setDir(d);
        // Avant le premier commit : l'index comparé à rien.
        QString text = shownText(show, [&] { show.showWorkingChanges(false); });
        QVERIFY2(text.contains(QStringLiteral("+un")), qPrintable(text));

        QVERIFY(git(d, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-m"), QStringLiteral("premier")}));
        text = shownText(show, [&] { show.showWorkingChanges(true); });
        QCOMPARE(text, QStringLiteral("Aucune modification en cours"));

        // Commit : en-tête, message, fichiers, diff.
        const QString first = run(d, {QStringLiteral("rev-parse"), QStringLiteral("HEAD")});
        text = shownText(show, [&] { show.showCommit(first); });
        QVERIFY2(text.startsWith(QStringLiteral("commit ") + first), qPrintable(text));
        QVERIFY(text.contains(QStringLiteral("premier")));
        QVERIFY(text.contains(QStringLiteral("a.txt | 1 +")));
        QVERIFY(text.contains(QStringLiteral("+un")));

        // Fusion : montrée par rapport à son premier parent (main).
        QVERIFY(git(d, {QStringLiteral("switch"), QStringLiteral("-q"), QStringLiteral("-c"), QStringLiteral("dev")}));
        writeFile(d + QStringLiteral("/b.txt"), "branche\n");
        QVERIFY(git(d, {QStringLiteral("add"), QStringLiteral("b.txt")}));
        QVERIFY(git(d, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-m"), QStringLiteral("dev")}));
        QVERIFY(git(d, {QStringLiteral("switch"), QStringLiteral("-q"), QStringLiteral("main")}));
        writeFile(d + QStringLiteral("/a.txt"), "un\ndeux\n");
        QVERIFY(git(d, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-am"), QStringLiteral("main")}));
        QVERIFY(git(d, {QStringLiteral("merge"), QStringLiteral("-q"), QStringLiteral("--no-edit"), QStringLiteral("dev")}));
        const QString merge = run(d, {QStringLiteral("rev-parse"), QStringLiteral("HEAD")});
        text = shownText(show, [&] { show.showCommit(merge); });
        QVERIFY2(text.contains(QStringLiteral("+branche")), qPrintable(text));
        QVERIFY(!text.contains(QStringLiteral("+deux")));

        // Modifications en cours : fichier suivi modifié, puis les non suivis.
        writeFile(d + QStringLiteral("/a.txt"), "un\ndeux\ntrois\n");
        writeFile(d + QStringLiteral("/neuf.txt"), "x\n");
        text = shownText(show, [&] { show.showWorkingChanges(true); });
        QVERIFY2(text.contains(QStringLiteral("+trois")), qPrintable(text));
        QVERIFY(text.endsWith(QStringLiteral("Fichiers non suivis :\n    neuf.txt\n")));
        QCOMPARE(show.text(), text);

        // Une demande remplace la précédente : un seul résultat, le dernier.
        QSignalSpy spy(&show, &GitShow::shown);
        show.showCommit(first);
        show.showCommit(merge);
        QVERIFY(spy.wait(10000));
        QTest::qWait(200);
        QCOMPARE(spy.size(), 1);
        QVERIFY(spy.first().at(0).toString().startsWith(QStringLiteral("commit ") + merge));

        // Commit inconnu : le message de git.
        text = shownText(show, [&] { show.showCommit(QStringLiteral("0123456789abcdef")); });
        QVERIFY(!text.isEmpty());
        QVERIFY(!text.startsWith(QStringLiteral("commit")));
    }
};

QTEST_MAIN(TestGitShow)
#include "tst_gitshow.moc"
