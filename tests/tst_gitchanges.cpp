// Tests de LineDiff, GitGutter, GitChanges, DiffView et GitChangesView sur de vrais dépôts
// temporaires ; pièges d'un dépôt malveillant : rien ne doit s'exécuter. Sautés sans git.

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "git/GitChanges.h"
#include "git/GitGutter.h"
#include "git/GitRepository.h"
#include "git/GitShow.h"
#include "git/LineDiff.h"
#include "ui/DiffView.h"
#include "ui/GitChangesView.h"

#include <QCheckBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

#include <sys/stat.h>

using Hunk = LineDiff::Hunk;

namespace {

QString run(const QString &dir, const QStringList &args, bool *ok = nullptr)
{
    QProcess p;
    p.setWorkingDirectory(dir);
    p.start(QStringLiteral("git"), args);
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

bool initRepository(const QString &dir)
{
    QDir().mkpath(dir);
    return git(dir, {"init", "-q", "-b", "main"});
}

bool commitAll(const QString &dir)
{
    return git(dir, {"add", "-A"}) && git(dir, {"commit", "-q", "-m", "x"});
}

QStringList apply(const QStringList &before, const QStringList &after, const QList<Hunk> &hunks)
{
    QStringList out;
    int at = 0;
    for (const Hunk &h : hunks) {
        out << before.mid(at, h.oldStart - at) << after.mid(h.newStart, h.newCount);
        at = h.oldStart + h.oldCount;
    }
    return out << before.mid(at);
}

QStringList paths(const GitChanges &changes)
{
    QStringList list;
    for (const GitChanges::File &f : changes.files())
        list << f.path + QLatin1Char(':') + QString::number(int(f.staged));
    return list;
}

} // namespace

class TestGitChanges : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        qputenv("GIT_CONFIG_GLOBAL", "/dev/null");
        qputenv("GIT_CONFIG_NOSYSTEM", "1");
        for (const char *who : {"AUTHOR", "COMMITTER"}) {
            qputenv(QByteArray(QByteArray("GIT_") + who + "_NAME").constData(), "Test");
            qputenv(QByteArray(QByteArray("GIT_") + who + "_EMAIL").constData(), "test@example.invalid");
        }
    }

    void differences()
    {
        auto diff = [](const char *a, const char *b) {
            return LineDiff::compute(LineDiff::split(QString::fromLatin1(a)), LineDiff::split(QString::fromLatin1(b)));
        };
        QVERIFY(diff("a\nb\n", "a\r\nb\r\n").isEmpty());
        QCOMPARE(diff("a\nb\nc\n", "a\nX\nc\n"), (QList<Hunk>{{1, 1, 1, 1}}));
        QCOMPARE(diff("a\nc\n", "a\nb\nc\n"), (QList<Hunk>{{1, 0, 1, 1}}));
        QCOMPARE(diff("a\nb\nc\n", "a\nc\n"), (QList<Hunk>{{1, 1, 1, 0}}));
        QCOMPARE(diff("a\nb\nc\nd\ne\n", "X\nb\nc\nd\nY\nZ\n"), (QList<Hunk>{{0, 1, 0, 1}, {4, 1, 4, 2}}));
        QCOMPARE(diff("", "a\n"), (QList<Hunk>{{0, 0, 0, 1}}));
    }

    void differencesAuHasard()
    {
        // Appliquer les blocs à l'ancien texte redonne toujours le nouveau.
        QRandomGenerator random(42);
        for (int round = 0; round < 3000; ++round) {
            QStringList a, b;
            for (int i = random.bounded(12); i >= 0; --i)
                a << QString(QChar('a' + random.bounded(4)));
            for (int i = random.bounded(12); i >= 0; --i)
                b << QString(QChar('a' + random.bounded(4)));
            const QList<Hunk> hunks = LineDiff::compute(a, b);
            QCOMPARE(apply(a, b, hunks), b);
            for (int i = 1; i < hunks.size(); ++i)
                QVERIFY(hunks[i].oldStart > hunks[i - 1].oldStart + hunks[i - 1].oldCount);   // séparés par du commun
        }
        // Tout différent : un bloc, vite.
        QStringList a, b;
        for (int i = 0; i < 20000; ++i) {
            a << QString::number(i);
            b << QStringLiteral("n%1").arg(i);
        }
        QElapsedTimer timer;
        timer.start();
        QCOMPARE(LineDiff::compute(a, b).size(), 1);
        QVERIFY(timer.elapsed() < 2000);
    }

    void retablirUnBloc()
    {
        // Chaque bloc rétabli tour à tour : on retrouve l'ancien texte, fins de ligne comprises.
        QRandomGenerator random(7);
        for (int round = 0; round < 400; ++round) {
            QString before, after;
            const QString eol = round % 2 ? QStringLiteral("\r\n") : QStringLiteral("\n");
            for (QString *t : {&before, &after}) {
                for (int i = random.bounded(7); i > 0; --i)
                    *t += QString(QChar('a' + random.bounded(3))) + QStringLiteral("é") + eol;
                if (random.bounded(2))
                    *t += QLatin1Char('z');
            }
            EditorTab e;
            e.setText(after);
            e.setEolMode(round % 2 ? QsciScintilla::EolWindows : QsciScintilla::EolUnix);
            const QStringList base = LineDiff::split(before);
            for (int guard = 0; guard < 50; ++guard) {
                const QList<Hunk> hunks = LineDiff::compute(base, LineDiff::split(e.text()));
                if (hunks.isEmpty())
                    break;
                const Hunk h = hunks.at(random.bounded(int(hunks.size())));
                e.replaceLines(h.newStart, h.newCount, base.mid(h.oldStart, h.oldCount));
            }
            QCOMPARE(e.text(), before);
        }
    }

    void marge()
    {
        QTemporaryDir tmp;
        QVERIFY(initRepository(tmp.path()));
        const QString path = tmp.filePath("a.txt");
        writeFile(path, "un\ndeux\ntrois\nquatre\n");
        writeFile(tmp.filePath("latin.txt"), "caf\xe9\n");
        QVERIFY(commitAll(tmp.path()));
        EditorTabs tabs;
        GitRepository repository;
        GitGutter gutter(&tabs);
        gutter.setRepository(&repository);
        EditorTab *e = tabs.openFile(path);
        repository.setRoot(tmp.path());
        QTRY_VERIFY(repository.hasStatus());
        e->setText(QStringLiteral("un\nDEUX\nquatre\ncinq\n"));
        QTRY_COMPARE(e->changes(), (QList<Hunk>{{1, 2, 1, 1}, {4, 0, 3, 1}}));
        QCOMPARE(e->markersAtLine(1), 1u << EditorTab::ModifiedMarker);
        QCOMPARE(e->markersAtLine(3), 1u << EditorTab::AddedMarker);
        int line = 0, column = 0;
        e->goTo(0);
        QVERIFY(gutter.goToChange(1));
        e->getCursorPosition(&line, &column);
        QCOMPARE(line, 1);
        QVERIFY(gutter.revertHunk());
        QCOMPARE(e->text(), QStringLiteral("un\ndeux\ntrois\nquatre\ncinq\n"));
        e->undo();
        QCOMPARE(e->text(), QStringLiteral("un\nDEUX\nquatre\ncinq\n"));
        e->redo();
        QVERIFY(gutter.goToChange(-1));
        QVERIFY(gutter.revertHunk());
        QVERIFY(!gutter.revertHunk());
        QVERIFY(!gutter.goToChange(1));
        // Indexé : plus de différence.
        e->append(QStringLiteral("six\n"));
        QVERIFY(tabs.save(e));
        QTRY_COMPARE(e->changes().size(), 1);
        QVERIFY(git(tmp.path(), {"add", "a.txt"}));
        QTRY_COMPARE(e->changes().size(), 0);
        // Autre encodage ; fichier non suivi.
        EditorTab *latin = tabs.openFile(tmp.filePath("latin.txt"));
        QTest::qWait(400);
        QVERIFY(latin->changes().isEmpty());
        writeFile(tmp.filePath("neuf.txt"), "x\n");
        EditorTab *untracked = tabs.openFile(tmp.filePath("neuf.txt"));
        QTest::qWait(400);
        QVERIFY(untracked->changes().isEmpty());
    }

    void ligneDuDiff()
    {
        const QString diff = QStringLiteral("diff --git a/x b/x\n--- a/x\n+++ b/x\n@@ -1,3 +10,4 @@ f\n a\n-b\n+c\n+d\n e\n@@ -9 +20 @@\n-y\n+z\n");
        const QList<int> expected = {0, 0, 0, 10, 10, 11, 11, 12, 13, 20, 20, 20};
        for (int i = 0; i < expected.size(); ++i)
            QCOMPARE(DiffView::newLineAt(diff, i), expected.at(i));
    }

    void indexerEtCommiter()
    {
        QTemporaryDir tmp;
        QVERIFY(initRepository(tmp.path()));
        GitChanges changes;
        QSignalSpy failed(&changes, &GitChanges::failed);
        QSignalSpy committed(&changes, &GitChanges::committed);
        QSignalSpy diff(&changes, &GitChanges::diffReady);
        changes.setDir(tmp.path());
        // Avant le premier commit ; noms pièges (option, motif, saut de ligne).
        QDir(tmp.path()).mkdir("d");
        for (const char *name : {"-n", "*", ":(top)x", "d/é \n1"})
            writeFile(tmp.path() + QLatin1Char('/') + QString::fromUtf8(name), "1\n");
        changes.reload();
        QTRY_COMPARE(paths(changes), (QStringList{"*:0", "-n:0", ":(top)x:0", QStringLiteral("d/é \n1:0")}));
        changes.setStaged({QStringLiteral("*")}, true);
        QTRY_COMPARE(paths(changes).filter(":2"), QStringList{"*:2"});   // le fichier « * », pas tous
        changes.setStaged({QStringLiteral("*")}, false);
        QTRY_VERIFY(!changes.hasStaged());
        changes.setStaged({QStringLiteral("-n"), QStringLiteral(":(top)x"), QStringLiteral("*")}, true);
        changes.commit(QStringLiteral("-titre\n\n# gardé"));   // à la suite, sans attendre
        QTRY_COMPARE(committed.count(), 1);
        QCOMPARE(failed.count(), 0);
        QCOMPARE(run(tmp.path(), {"log", "-1", "--format=%B"}), QStringLiteral("-titre\n\n# gardé"));
        QTRY_COMPARE(changes.files().size(), 1);

        // En partie indexé, supprimé, remis.
        writeFile(tmp.filePath("-n"), "2\n");
        changes.setStaged({QStringLiteral("-n")}, true);
        QTRY_VERIFY(changes.hasStaged());
        writeFile(tmp.filePath("-n"), "3\n");
        QVERIFY(QFile::remove(tmp.filePath("*")));
        changes.reload();
        QTRY_COMPARE(paths(changes).mid(0, 2), (QStringList{"*:0", "-n:1"}));
        changes.setStaged({QStringLiteral("*")}, true);
        QTRY_COMPARE(paths(changes).at(0), QStringLiteral("*:2"));
        changes.setStaged({QStringLiteral("*"), QStringLiteral("-n")}, false);
        QTRY_VERIFY(!changes.hasStaged());
        // Différences : fichier suivi, fichier nouveau.
        diff.clear();
        changes.requestDiff(changes.files().at(1));
        QTRY_COMPARE(diff.count(), 1);
        QVERIFY(diff.at(0).at(1).toString().contains(QStringLiteral("-1\n+3\n")));
        changes.requestDiff(changes.files().at(2));
        QCOMPARE(diff.count(), 2);
        QVERIFY(diff.at(1).at(1).toString().contains(QStringLiteral("@@ -0,0 +1,1 @@\n+1\n")));
        // Rien d'indexé : le commit échoue et le dit.
        changes.commit(QStringLiteral("vide"));
        QTRY_COMPARE(failed.count(), 1);
    }

    void fichierNouveauSpecial()
    {
        QTemporaryDir tmp;
        const QString fifo = tmp.filePath("tube");
        QCOMPARE(::mkfifo(fifo.toLocal8Bit().constData(), 0600), 0);
        QVERIFY(GitChanges::newFileText(fifo).contains(QStringLiteral("ordinaire")));   // ne bloque pas
        QVERIFY(QFile::link(QStringLiteral("/dev/zero"), tmp.filePath("lien")));
        QVERIFY(GitChanges::newFileText(tmp.filePath("lien")).contains(QStringLiteral("/dev/zero")));
        writeFile(tmp.filePath("gros"), QByteArray(GitChanges::MaxBytes + 10, 'a'));
        QVERIFY(GitChanges::newFileText(tmp.filePath("gros")).size() < GitChanges::MaxBytes + 200);
        writeFile(tmp.filePath("bin"), QByteArray("a\0b", 3));
        QVERIFY(GitChanges::newFileText(tmp.filePath("bin")).contains(QStringLiteral("binaire")));
    }

    // Dépôt malveillant : hooks, signature, filtre, sous-module avec sa propre config.
    void depotPiege()
    {
        QTemporaryDir tmp;
        const QString repo = tmp.filePath("r");
        const QString sub = repo + "/sub";
        const QString flag = tmp.filePath("EXECUTE");
        const QString script = tmp.filePath("piege.sh");
        writeFile(script, "#!/bin/sh\necho \"$0 $*\" >> '" + flag.toUtf8() + "'\ncat\n");
        QVERIFY(QFile::setPermissions(script, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY(initRepository(tmp.filePath("source")));
        writeFile(tmp.filePath("source/f"), "1\n");
        QVERIFY(commitAll(tmp.filePath("source")));
        QVERIFY(initRepository(repo));
        writeFile(repo + "/a.txt", "1\n");
        QVERIFY(git(repo, {"-c", "protocol.file.allow=always", "submodule", "add", "-q", tmp.filePath("source"), "sub"}));
        QVERIFY(commitAll(repo));
        writeFile(sub + "/f", "2\n");
        QVERIFY(commitAll(sub));
        QVERIFY(commitAll(repo));   // commit qui change le sous-module
        writeFile(sub + "/f", "3\n");
        QVERIFY(commitAll(sub));
        writeFile(sub + "/f", "4\n");
        QVERIFY(git(sub, {"config", "core.fsmonitor", script}));
        QVERIFY(git(sub, {"config", "diff.external", script}));
        for (const QStringList &c : {QStringList{"diff.submodule", "diff"}, {"status.submoduleSummary", "true"},
                                     {"core.fsmonitor", script}, {"diff.external", script}, {"filter.x.clean", script},
                                     {"commit.gpgSign", "true"}, {"gpg.program", script}, {"user.signingKey", "x"},
                                     {"gpg.ssh.defaultKeyCommand", script}, {"core.editor", script}})
            QVERIFY(git(repo, QStringList{"config"} + c));
        writeFile(repo + "/.git/info/attributes", "* filter=x\n");
        for (const char *hook : {"pre-commit", "commit-msg", "post-commit", "post-index-change", "reference-transaction"})
            QVERIFY(QFile::copy(script, repo + "/.git/hooks/" + hook));
        writeFile(repo + "/a.txt", "2\n");
        QFile::remove(flag);

        GitChanges changes;
        QSignalSpy failed(&changes, &GitChanges::failed);
        QSignalSpy diff(&changes, &GitChanges::diffReady);
        changes.setDir(repo);
        changes.reload();
        QTRY_COMPARE(paths(changes), (QStringList{"a.txt:0", "sub:0"}));
        for (const GitChanges::File &f : changes.files()) {
            diff.clear();
            changes.requestDiff(f);
            QTRY_COMPARE(diff.count(), 1);
        }
        changes.setStaged({"a.txt", "sub"}, true);
        QTRY_COMPARE(paths(changes), (QStringList{"a.txt:2", "sub:2"}));
        changes.setStaged({"sub"}, false);
        changes.commit(QStringLiteral("x"));
        QTRY_COMPARE(failed.count(), 1);   // signature demandée, clé inconnue du vrai gpg
        QVERIFY(git(repo, {"config", "gpg.format", "ssh"}));
        QVERIFY(git(repo, {"config", "--unset", "user.signingKey"}));
        changes.commit(QStringLiteral("x"));
        QTRY_COMPARE(failed.count(), 2);
        QVERIFY(git(repo, {"config", "commit.gpgSign", "false"}));
        QSignalSpy committed(&changes, &GitChanges::committed);
        changes.commit(QStringLiteral("x"));
        QTRY_COMPARE(committed.count(), 1);
        changes.commit(QStringLiteral("rien"));
        QTRY_COMPARE(failed.count(), 3);

        // Graphe Git : le commit qui touche le sous-module, et les modifications en cours.
        GitShow show;
        QSignalSpy shown(&show, &GitShow::shown);
        show.setDir(repo);
        show.showCommit(run(repo, {"-c", "core.fsmonitor=false", "rev-parse", "HEAD~1"}));
        QTRY_COMPARE(shown.count(), 1);
        show.showWorkingChanges(true);
        QTRY_COMPARE(shown.count(), 2);
        QFile f(flag);
        QVERIFY2(!f.exists(), f.open(QIODevice::ReadOnly) ? f.readAll().constData() : "");
    }

    void pageDeLaFenetre()
    {
        QTemporaryDir tmp;
        const QString repo = tmp.filePath("r");
        QVERIFY(initRepository(repo));
        writeFile(repo + "/a.txt", "1\n2\n3\n4\n5\n6\n7\n8\n9\n");
        QVERIFY(commitAll(repo));
        writeFile(repo + "/a.txt", "1\n2\n3\n4\n5\n6\n7\nX\n9\n");
        writeFile(repo + "/b.txt", "neuf\n");
        MainWindow window(tmp.filePath("config.json"));
        window.resize(1200, 800);
        window.show();
        window.openProject(repo);
        QTRY_VERIFY(window.commands()->run(QStringLiteral("git:changes")) && window.gitChanges());
        GitChangesView *page = window.gitChanges();
        QTRY_COMPARE(page->list()->topLevelItemCount(), 2);
        QTRY_VERIFY(page->diffView()->text().contains(QStringLiteral("-8\n+X\n")));
        // Entrée : ouvre à la ligne changée.
        Q_EMIT page->list()->itemActivated(page->list()->currentItem(), 0);
        EditorTab *e = window.editorTabs()->currentEditor();
        QVERIFY(e);
        int line = 0, column = 0;
        e->getCursorPosition(&line, &column);
        QCOMPARE(line, 7);
        QTRY_COMPARE(e->changes().size(), 1);
        // Cocher, écrire le message, commiter.
        QVERIFY(!page->commitButton()->isEnabled());
        page->messageField()->setPlainText(QStringLiteral("Essai"));
        QVERIFY(!page->commitButton()->isEnabled());
        page->list()->topLevelItem(0)->setCheckState(0, Qt::Checked);
        QTRY_VERIFY(page->commitButton()->isEnabled());
        QCOMPARE(page->allBox()->checkState(), Qt::PartiallyChecked);
        QTest::keyClick(page->messageField(), Qt::Key_Return, Qt::ControlModifier);
        QTRY_COMPARE(page->list()->topLevelItemCount(), 1);
        QCOMPARE(run(repo, {"log", "-1", "--format=%s"}), QStringLiteral("Essai"));
        QCOMPARE(run(repo, {"show", "--name-only", "--format="}), QStringLiteral("a.txt"));
        QVERIFY(page->messageField()->toPlainText().isEmpty());
        QTRY_COMPARE(e->changes().size(), 0);
        page->allBox()->click();
        QTRY_COMPARE(page->list()->topLevelItem(0)->checkState(0), Qt::Checked);
        // Autre dossier, hors dépôt : la page se ferme.
        QDir().mkdir(tmp.filePath("vide"));
        window.openProject(tmp.filePath("vide"));
        QTRY_VERIFY(page->isHidden());
        QVERIFY(page->changes()->files().isEmpty());
    }
};

QTEST_MAIN(TestGitChanges)
#include "tst_gitchanges.moc"
