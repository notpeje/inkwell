// Tests du graphe Git : badges des références, modèle (colonnes, infobulle, ligne d'un
// commit, ligne des modifications en cours), page sur un vrai dépôt temporaire
// (chargement, résumé, diff du commit choisi, copie du commit, échap),
// dessin sans plantage, et intégration à la fenêtre : rien avant git:graph, une seule page
// à droite (graphe ou résultats de recherche), pas de graphe hors dépôt. Les tests avec git
// sont sautés s'il n'est pas installé.

#include "app/CommandRegistry.h"
#include "app/KeymapManager.h"
#include "app/MainWindow.h"
#include "app/SearchController.h"
#include "git/GitLog.h"
#include "git/GitLogModel.h"
#include "git/GitRepository.h"
#include "git/GitShow.h"
#include "ui/GitGraphDelegate.h"
#include "ui/GitGraphView.h"
#include "ui/SearchResultsView.h"

#include <Qsci/qsciscintilla.h>

#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeView>

namespace {

using Badge = GitGraphDelegate::Badge;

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

// Dépôt à trois commits, une branche dev et une étiquette.
bool makeRepo(const QString &d)
{
    auto commit = [&](const QString &message) {
        QFile f(d + QStringLiteral("/a.txt"));
        if (!f.open(QIODevice::Append))
            return false;
        f.write(message.toUtf8() + '\n');
        f.close();
        return git(d, {QStringLiteral("add"), QStringLiteral("a.txt")})
               && git(d, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-m"), message});
    };
    return git(d, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")})
           && commit(QStringLiteral("un")) && git(d, {QStringLiteral("branch"), QStringLiteral("dev")})
           && commit(QStringLiteral("deux")) && git(d, {QStringLiteral("tag"), QStringLiteral("v1")})
           && commit(QStringLiteral("trois"));
}

GitLog::Commit commit(const QString &oid, const QString &subject, const QStringList &parents = {})
{
    GitLog::Commit c;
    c.oid = oid;
    c.subject = subject;
    c.parents = parents;
    c.author = QStringLiteral("Zoé");
    c.time = 1700000000;
    return c;
}

} // namespace

class TestGitGraphView : public QObject
{
    Q_OBJECT

    QTemporaryDir m_config;
    QString configPath() const { return m_config.filePath(QStringLiteral("config.json")); }

private Q_SLOTS:
    void badges()
    {
        const QList<Badge> b = GitGraphDelegate::badges(
            {QStringLiteral("HEAD -> refs/heads/main"), QStringLiteral("refs/remotes/origin/main"),
             QStringLiteral("refs/remotes/origin/HEAD"), QStringLiteral("tag: refs/tags/v1.0"),
             QStringLiteral("refs/heads/feature/x"), QStringLiteral("refs/stash")});
        QCOMPARE(b.size(), 5);   // origin/HEAD écarté
        QCOMPARE(b.at(0), (Badge{Badge::Branch, QStringLiteral("main"), true}));
        QCOMPARE(b.at(1), (Badge{Badge::Remote, QStringLiteral("origin/main"), false}));
        QCOMPARE(b.at(2), (Badge{Badge::Tag, QStringLiteral("v1.0"), false}));
        QCOMPARE(b.at(3), (Badge{Badge::Branch, QStringLiteral("feature/x"), false}));
        QCOMPARE(b.at(4), (Badge{Badge::Other, QStringLiteral("stash"), false}));
        // HEAD détaché.
        QCOMPARE(GitGraphDelegate::badges({QStringLiteral("HEAD")}), (QList<Badge>{{Badge::Head, QStringLiteral("HEAD"), false}}));
    }

    void modele()
    {
        GitLogModel model;
        model.setCommits({commit(QStringLiteral("bbbbbbbbbb"), QStringLiteral("deux"), {QStringLiteral("aaaaaaaaaa")}),
                          commit(QStringLiteral("aaaaaaaaaa"), QStringLiteral("un"))});
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.columnCount(), int(GitLogModel::ColumnCount));
        QCOMPARE(model.index(0, GitLogModel::DescriptionColumn).data().toString(), QStringLiteral("deux"));
        QCOMPARE(model.index(0, GitLogModel::AuthorColumn).data().toString(), QStringLiteral("Zoé"));
        QCOMPARE(model.index(0, GitLogModel::DateColumn).data().toString(), GitLogModel::shortTime(1700000000, QDate::currentDate()));
        // Date courte : l'heure le jour même, l'année seulement si elle diffère.
        const QDateTime when(QDate(2026, 12, 13), QTime(14, 5));
        const qint64 secs = when.toSecsSinceEpoch();
        QCOMPARE(GitLogModel::shortTime(secs, QDate(2026, 12, 13)), QStringLiteral("14:05"));
        QVERIFY(!GitLogModel::shortTime(secs, QDate(2026, 12, 15)).contains(QStringLiteral("2026")));
        QVERIFY(GitLogModel::shortTime(secs, QDate(2027, 1, 1)).contains(QStringLiteral("2026")));
        QCOMPARE(model.index(0, GitLogModel::OidColumn).data().toString(), QStringLiteral("bbbbbbb"));
        QCOMPARE(model.index(1, 2).data(GitLogModel::OidRole).toString(), QStringLiteral("aaaaaaaaaa"));
        QVERIFY(model.index(0, 0).data(Qt::ToolTipRole).toString().startsWith(QStringLiteral("bbbbbbbbbb\n")));
        QCOMPARE(model.rowOf(QStringLiteral("aaaaaaaaaa")), 1);
        QCOMPARE(model.rowOf(QStringLiteral("zzz")), -1);
        QCOMPARE(model.graphWidth(), 1);
        QCOMPARE(model.layoutRow(1).column, 0);

        // Modifications en cours : une ligne en tête, reliée à HEAD, sans commit.
        model.setWorkingChanges(true, QStringLiteral("bbbbbbbbbb"));
        QCOMPARE(model.rowCount(), 3);
        QVERIFY(model.isWorkingRow(0));
        QVERIFY(!model.isWorkingRow(1));
        QCOMPARE(model.index(0, 0).data().toString(), QStringLiteral("Modifications en cours"));
        QVERIFY(model.index(0, 0).data(GitLogModel::OidRole).toString().isEmpty());
        QVERIFY(!model.index(0, GitLogModel::DateColumn).data().isValid());
        QCOMPARE(model.rowOf(QStringLiteral("bbbbbbbbbb")), 1);
        QCOMPARE(model.layoutRow(0).column, model.layoutRow(1).column);   // même voie que HEAD
        QCOMPARE(model.graphWidth(), 1);
        // Un nouvel historique garde la ligne ; plus de modifications : elle disparaît.
        model.setCommits({commit(QStringLiteral("aaaaaaaaaa"), QStringLiteral("un"))});
        QCOMPARE(model.rowCount(), 2);
        model.setWorkingChanges(false, QStringLiteral("aaaaaaaaaa"));
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(!model.isWorkingRow(0));
    }

    void page()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir dir;
        QVERIFY(makeRepo(dir.path()));
        GitGraphView view;
        view.resize(700, 300);
        view.setDir(dir.path());
        QCOMPARE(view.model()->rowCount(), 0);   // rien avant reload()
        view.reload();
        QTRY_COMPARE_WITH_TIMEOUT(view.model()->rowCount(), 3, 10000);
        QCOMPARE(view.summary(), QStringLiteral("3 commits"));
        QCOMPARE(view.model()->index(0, 0).data().toString(), QStringLiteral("trois"));
        QVERIFY(view.model()->commit(1).refs.contains(QStringLiteral("tag: refs/tags/v1")));
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        view.grab();   // dessin des voies et des badges

        // Rien de choisi : pas de diff lu.
        QVERIFY(!view.gitShow()->isLoading());
        QVERIFY(!view.diffView()->text().contains(QStringLiteral("diff --git")));

        // Commit choisi : ses modifications sous le graphe.
        view.tree()->setCurrentIndex(view.model()->index(2, 0));
        QTRY_VERIFY_WITH_TIMEOUT(view.diffView()->text().contains(QStringLiteral("+un")), 10000);
        QVERIFY(view.details().startsWith(view.model()->commit(2).oid.left(7)));
        QVERIFY(view.details().contains(GitLogModel::formatTime(view.model()->commit(2).time)));
        QVERIFY(view.details().contains(view.model()->commit(2).author));
        QVERIFY(view.diffView()->isReadOnly());
        // Flèche vers le haut : le commit suivant.
        view.focusList();
        QTest::keyClick(view.tree(), Qt::Key_Up);
        QTRY_VERIFY_WITH_TIMEOUT(view.diffView()->text().contains(QStringLiteral("+deux")), 10000);

        // ctrl-c : commit copié ; Entrée ne copie plus.
        QSignalSpy message(&view, &GitGraphView::message);
        view.tree()->setCurrentIndex(view.model()->index(2, 0));
        QTest::keyClick(view.tree(), Qt::Key_Return);
        QCOMPARE(message.size(), 0);
        QTest::keyClick(view.tree(), Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(message.size(), 1);
        QCOMPARE(QApplication::clipboard()->text(), view.model()->commit(2).oid);

        // Modifications en cours : ligne en tête, diff de l'arbre de travail.
        {
            QFile f(dir.filePath(QStringLiteral("a.txt")));
            QVERIFY(f.open(QIODevice::Append));
            f.write("en cours\n");
        }
        view.setWorkingChanges(true, view.model()->commit(0).oid);
        QCOMPARE(view.model()->rowCount(), 4);
        QCOMPARE(view.tree()->currentIndex().row(), 3);   // la sélection suit son commit
        view.tree()->setCurrentIndex(view.model()->index(0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(view.diffView()->text().contains(QStringLiteral("+en cours")), 10000);
        view.setWorkingChanges(false, view.model()->commit(1).oid);
        QCOMPARE(view.model()->rowCount(), 3);
        view.tree()->setCurrentIndex(view.model()->index(2, 0));
        QTRY_VERIFY_WITH_TIMEOUT(view.diffView()->text().contains(QStringLiteral("+un")), 10000);

        // La sélection suit son commit après un nouveau commit.
        QVERIFY(git(dir.path(), {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("--allow-empty"),
                                 QStringLiteral("-m"), QStringLiteral("quatre")}));
        view.reload();
        QTRY_COMPARE_WITH_TIMEOUT(view.model()->rowCount(), 4, 10000);
        QCOMPARE(view.tree()->currentIndex().row(), 3);
        QVERIFY(view.diffView()->text().contains(QStringLiteral("+un")));

        // Échap : fermeture demandée.
        QSignalSpy close(&view, &GitGraphView::closeRequested);
        QTest::keyClick(view.tree(), Qt::Key_Escape);
        QCOMPARE(close.size(), 1);

        // Plus de dépôt : page vidée.
        view.setDir({});
        QCOMPARE(view.model()->rowCount(), 0);
    }

    void fenetre()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir dir;
        QVERIFY(makeRepo(dir.path()));
        MainWindow window(configPath());
        QCOMPARE(window.keymap()->shortcuts(QStringLiteral("git:graph")),
                 QList<QKeySequence>{QKeySequence(QStringLiteral("Ctrl+Shift+G"))});
        window.openProject(dir.path());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY_WITH_TIMEOUT(window.gitRepository()->hasStatus(), 10000);
        QVERIFY(!window.gitGraph());   // rien avant git:graph

        QVERIFY(window.commands()->run(QStringLiteral("git:graph")));
        GitGraphView *graph = window.gitGraph();
        QVERIFY(graph);
        QVERIFY(graph->isVisible());
        QTRY_COMPARE_WITH_TIMEOUT(graph->model()->rowCount(), 3, 10000);
        QVERIFY(graph->width() > 0);
        QVERIFY(!graph->model()->hasWorkingChanges());

        // Fichier modifié (vu par GitRepository) : ligne des modifications en cours.
        {
            QFile f(dir.filePath(QStringLiteral("a.txt")));
            QVERIFY(f.open(QIODevice::Append));
            f.write("en cours\n");
        }
        window.gitRepository()->refresh();
        QTRY_VERIFY_WITH_TIMEOUT(graph->model()->hasWorkingChanges(), 10000);
        QCOMPARE(graph->model()->rowCount(), 4);
        QVERIFY(git(dir.path(), {QStringLiteral("checkout"), QStringLiteral("--"), QStringLiteral("a.txt")}));
        window.gitRepository()->refresh();
        QTRY_VERIFY_WITH_TIMEOUT(!graph->model()->hasWorkingChanges(), 10000);

        // Un nouveau commit (vu par GitRepository) relit le graphe visible.
        QVERIFY(git(dir.path(), {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("--allow-empty"),
                                 QStringLiteral("-m"), QStringLiteral("quatre")}));
        window.gitRepository()->refresh();
        QTRY_COMPARE_WITH_TIMEOUT(graph->model()->rowCount(), 4, 10000);

        // Résultats de recherche : le graphe s'efface ; git:graph : les résultats s'effacent.
        window.search()->showFilePreview();
        QVERIFY(window.searchResults()->isVisible());
        QVERIFY(graph->isHidden());
        QVERIFY(window.commands()->run(QStringLiteral("git:graph")));
        QVERIFY(graph->isVisible());
        QVERIFY(window.searchResults()->isHidden());

        // git:graph bascule.
        QVERIFY(window.commands()->run(QStringLiteral("git:graph")));
        QVERIFY(graph->isHidden());
    }

    void horsDepot()
    {
        QTemporaryDir dir;
        MainWindow window(configPath());
        window.openProject(dir.path());
        QTest::qWait(200);
        QVERIFY(window.commands()->run(QStringLiteral("git:graph")));
        QVERIFY(!window.gitGraph() || window.gitGraph()->isHidden());
    }
};

QTEST_MAIN(TestGitGraphView)
#include "tst_gitgraphview.moc"
