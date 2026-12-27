// Tests d'EditorColumns, seule puis dans la fenêtre : ouvrir à droite, déplacer sans perte,
// colonne active, fermeture, pas de doublon.

#include "app/CommandRegistry.h"
#include "app/FileActions.h"
#include "app/FileSyncController.h"
#include "app/MainWindow.h"
#include "app/SearchController.h"
#include "editor/EditorColumns.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "git/GitRepository.h"
#include "project/FileWatcher.h"
#include "terminal/TerminalPanel.h"
#include "ui/FindBar.h"
#include "ui/MarkdownView.h"
#include "ui/MenuButton.h"

#include <QApplication>
#include <QFile>
#include <QLineEdit>
#include <QProcess>
#include <QSignalSpy>
#include <QSplitter>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTest>

namespace {

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

struct Files {
    QTemporaryDir tmp;
    QString make(const char *name, const QByteArray &data = "un\ndeux\n") const
    {
        const QString path = tmp.filePath(QLatin1String(name));
        QFile f(path);
        if (f.open(QIODevice::WriteOnly))
            f.write(data);
        return path;
    }
    QString a = make("a.txt");
    QString b = make("b.txt");
    QString c = make("c.txt");
};

// Fenêtre montrée, a.txt à gauche et b.txt à droite, active.
struct Window {
    Files files;
    MainWindow window{files.tmp.filePath(QStringLiteral("conf/config.json"))};
    EditorColumns *columns = window.editorColumns();
    EditorTab *a = nullptr;
    EditorTab *b = nullptr;

    bool open()
    {
        window.resize(1200, 700);
        window.openProject(files.tmp.path());
        window.show();
        if (!QTest::qWaitForWindowActive(&window))
            return false;
        window.openFile(files.a);
        a = columns->currentEditor();
        b = columns->openBeside(files.b);
        return a && b && columns->right();
    }
    void run(const char *id) { window.commands()->run(QLatin1String(id)); }
};

} // namespace

class TestEditorColumns : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { qRegisterMetaType<EditorTab *>(); }   // lu par les QSignalSpy

    void ouvreADroite()
    {
        Files f;
        QSplitter splitter;
        EditorColumns columns(&splitter);
        splitter.resize(1000, 400);
        splitter.show();
        QSignalSpy added(&columns, &EditorColumns::columnAdded);
        // Aucun onglet : ouverture ordinaire.
        columns.openBeside(f.a);
        QVERIFY(!columns.right());
        QCOMPARE(columns.left()->count(), 1);
        // Seul fichier ouvert : il reste où il est.
        columns.openBeside(f.a);
        QVERIFY(!columns.right());
        QCOMPARE(added.size(), 0);

        EditorTab *b = columns.openBeside(f.b);
        QVERIFY(columns.right());
        QCOMPARE(columns.active(), columns.right());
        QCOMPARE(columns.currentEditor(), b);
        QVERIFY(std::abs(columns.left()->width() - columns.right()->width()) <= 1);
        QVERIFY(columns.isOnRight(f.b));
        QVERIFY(!columns.isOnRight(f.a));

        // Pas de doublon ; la colonne du fichier devient active.
        columns.openFile(f.a);
        QCOMPARE(columns.active(), columns.left());
        columns.openFile(f.b);
        QCOMPARE(columns.active(), columns.right());
        QCOMPARE(columns.editors().size(), 2);
        // Nouveau fichier : dans la colonne active.
        columns.openFile(f.c);
        QCOMPARE(columns.right()->count(), 2);
    }

    void fichierIllisible()
    {
        Files f;
        QSplitter splitter;
        EditorColumns columns(&splitter);
        QSignalSpy errors(&columns, &EditorColumns::errorOccurred);
        columns.openFile(f.a);
        QVERIFY(!columns.openBeside(f.tmp.path()));   // un dossier
        QCOMPARE(errors.size(), 1);
        QVERIFY(!columns.right());
        QCOMPARE(columns.active(), columns.left());
    }

    void deplaceSansPerte()
    {
        Files f;
        QSplitter splitter;
        EditorColumns columns(&splitter);
        QSignalSpy opened(&columns, &EditorColumns::editorOpened);
        columns.openFile(f.b);
        EditorTab *a = columns.openFile(f.a);
        a->insertAt(QStringLiteral("zéro\n"), 0, 0);
        a->setCursorPosition(2, 3);
        QCOMPARE(columns.openBeside(f.a), a);
        QCOMPARE(columns.columnOf(a), columns.right());
        QCOMPARE(columns.left()->count(), 1);
        QCOMPARE(opened.size(), 2);   // déplacé, pas rouvert
        QVERIFY(a->isModified());
        QVERIFY(columns.right()->tabText(0).contains(QStringLiteral("●")));
        int line = 0, column = 0;
        a->getCursorPosition(&line, &column);
        QCOMPARE(line, 2);
        QCOMPARE(column, 3);
        a->undo();
        QCOMPARE(a->text(), QStringLiteral("un\ndeux\n"));
        QVERIFY(!columns.right()->tabText(0).contains(QStringLiteral("●")));
        // L'ancienne colonne ne suit plus cet onglet.
        QSignalSpy saved(&columns, &EditorColumns::fileSaved);
        a->append(QStringLiteral("x"));
        QVERIFY(columns.save(a));
        QCOMPARE(saved.size(), 1);
        a->append(QStringLiteral("x"));
        // Déjà à droite : retour à gauche, la droite vide disparaît.
        columns.openBeside(f.a);
        QVERIFY(!columns.right());
        QCOMPARE(columns.left()->count(), 2);
        QCOMPARE(columns.currentEditor(), a);
        QVERIFY(a->isModified());
    }

    void colonneVide()
    {
        Files f;
        QSplitter splitter;
        EditorColumns columns(&splitter);
        columns.openFile(f.a);
        EditorTab *b = columns.openBeside(f.b);
        EditorTabs *second = columns.right();
        // La gauche se vide : l'autre prend sa place.
        QSignalSpy current(&columns, &EditorColumns::currentEditorChanged);
        QVERIFY(columns.close(columns.findEditor(f.a)));
        QVERIFY(!columns.right());
        QCOMPARE(columns.left(), second);
        QCOMPARE(splitter.indexOf(second), 0);
        QCOMPARE(columns.currentEditor(), b);
        // La colonne rouverte est bien à droite.
        columns.openBeside(f.c);
        QVERIFY(columns.right());
        QVERIFY(splitter.indexOf(columns.right()) > splitter.indexOf(columns.left()));
        // La droite, active, se vide.
        current.clear();
        QVERIFY(columns.close(columns.currentEditor()));
        QVERIFY(!columns.right());
        QCOMPARE(columns.active(), columns.left());
        QCOMPARE(current.last().at(0).value<EditorTab *>(), b);
        QVERIFY(columns.close(b));
        QVERIFY(!columns.currentEditor());
        QVERIFY(columns.openFile(f.a));
    }

    void enregistrerSousSansDoublon()
    {
        Files f;
        QSplitter splitter;
        EditorColumns columns(&splitter);
        QSignalSpy errors(&columns, &EditorColumns::errorOccurred);
        columns.openFile(f.a);
        EditorTab *b = columns.openBeside(f.b);
        columns.right()->setPathAsker([&f](EditorTab *) { return f.a; });
        QVERIFY(!columns.right()->saveAs(b));
        QCOMPARE(errors.size(), 1);
        QCOMPARE(b->filePath(), EditorTab::normalizedPath(f.b));
    }

    void fermetureDemandeDesDeuxCotes()
    {
        Files f;
        QSplitter splitter;
        EditorColumns columns(&splitter);
        columns.openFile(f.a)->append(QStringLiteral("x"));
        columns.openBeside(f.b)->append(QStringLiteral("x"));
        QStringList asked;
        for (EditorTabs *tabs : {columns.left(), columns.right()}) {
            tabs->setCloseAsker([&asked](EditorTab *e) {
                asked << e->displayName();
                return EditorTabs::CloseChoice::Discard;
            });
        }
        QVERIFY(columns.confirmCloseAll());
        QCOMPARE(asked, (QStringList{QStringLiteral("a.txt"), QStringLiteral("b.txt")}));
    }

    void colonneActiveSuitLeCurseur()
    {
        Window w;
        QVERIFY(w.open());
        QTRY_VERIFY(w.b->hasFocus());
        QVERIFY(w.window.windowTitle().startsWith(QStringLiteral("b.txt")));
        w.a->setFocus();
        QCOMPARE(w.columns->active(), w.columns->left());
        QVERIFY(w.window.windowTitle().startsWith(QStringLiteral("a.txt")));

        w.run("window:focus-pane-on-right");
        QVERIFY(w.b->hasFocus());
        QCOMPARE(w.window.editorTabs(), w.columns->right());
        QTest::keyClick(w.b, Qt::Key_K, Qt::ControlModifier);
        QTest::keyClick(w.b, Qt::Key_Left, Qt::ControlModifier);
        QTRY_VERIFY(w.a->hasFocus());
        QCOMPARE(w.columns->active(), w.columns->left());

        // Clic sur l'onglet courant de l'autre colonne.
        QTabBar *bar = w.columns->right()->tabBar();
        QTest::mouseClick(bar, Qt::LeftButton, {}, bar->tabRect(0).center());
        QVERIFY(w.b->hasFocus());
        QCOMPARE(w.columns->active(), w.columns->right());

        // Page qui se ferme avec le focus : il revient à la colonne active, pas à l'autre.
        w.run("find-and-replace:show");
        QTRY_VERIFY(w.window.findBar()->findField()->hasFocus());
        w.window.findBar()->hide();
        QCOMPARE(w.columns->active(), w.columns->right());
        QVERIFY(!w.a->hasFocus());
    }

    // Fermer l'onglet où l'on tape rend le curseur à celui qui s'affiche, sans jamais le prendre ailleurs.
    void fermerGardeLeCurseur()
    {
        Window w;
        QVERIFY(w.open());
        const auto clickCross = [](EditorTabs *tabs, int index) {
            QWidget *cross = tabs->tabBar()->tabButton(index, QTabBar::RightSide);
            QVERIFY(cross);
            QTest::mouseClick(cross, Qt::LeftButton);
        };

        // Colonne active, à la croix.
        w.window.openFile(w.files.c);
        QTRY_COMPARE(QApplication::focusWidget(), w.columns->currentEditor());
        clickCross(w.columns->right(), w.columns->right()->currentIndex());
        QCOMPARE(w.columns->currentEditor(), w.b);
        QTRY_COMPARE(QApplication::focusWidget(), w.b);

        // Dans l'autre colonne : le curseur ne bouge pas.
        w.window.openFile(w.files.c);
        w.run("window:focus-pane-on-left");
        QTRY_COMPARE(QApplication::focusWidget(), w.a);
        clickCross(w.columns->right(), w.columns->right()->currentIndex());
        QCOMPARE(w.columns->right()->count(), 1);
        QTest::qWait(20);
        QCOMPARE(QApplication::focusWidget(), w.a);

        // Une seule colonne, au clavier ; le fichier modifié demande d'abord.
        w.columns->close(w.b);
        QTRY_VERIFY(!w.columns->right());
        EditorTab *c = w.columns->openFile(w.files.c);
        QTRY_COMPARE(QApplication::focusWidget(), c);
        QTest::keyClicks(c, QStringLiteral("x"));
        QVERIFY(c->isModified());
        w.columns->left()->setCloseAsker([](EditorTab *) { return EditorTabs::CloseChoice::Discard; });
        w.run("core:close");
        QCOMPARE(w.columns->currentEditor(), w.a);
        QTRY_COMPARE(QApplication::focusWidget(), w.a);
    }

    // Lire l'autre fichier à la molette ne déplace pas le curseur.
    void moletteSansActiver()
    {
        Window w;
        QVERIFY(w.open());
        w.run("window:focus-pane-on-left");
        QTRY_VERIFY(w.a->hasFocus());
        const QPoint center = w.b->viewport()->rect().center();
        QTest::wheelEvent(w.window.windowHandle(), w.b->viewport()->mapTo(&w.window, center), QPoint(0, -120));
        QCoreApplication::processEvents();
        QVERIFY(w.a->hasFocus());
        QCOMPARE(w.columns->active(), w.columns->left());
    }

    // Fichier de l'aperçu fermé dans la colonne inactive : l'aperçu se ferme aussi.
    void apercuDuFichierFerme()
    {
        Window w;
        const QString md = w.files.make("n.md", "# Titre\n");
        QVERIFY(w.open());
        w.run("window:focus-pane-on-left");
        w.window.openFile(md);
        w.run("markdown-preview:toggle");
        const auto *view = w.window.findChild<MarkdownView *>();
        QVERIFY(view && view->isVisible());
        w.run("window:focus-pane-on-right");
        QVERIFY(view->isVisible());
        QVERIFY(w.columns->close(w.columns->findEditor(md)));
        QVERIFY(!view->isVisible());
    }

    void commandesSurLaColonneActive()
    {
        Window w;
        QVERIFY(w.open());
        w.a->append(QStringLiteral("gauche\n"));
        w.b->append(QStringLiteral("droite\n"));
        w.run("core:save");
        QVERIFY(readFile(w.files.b).contains("droite"));
        QVERIFY(!readFile(w.files.a).contains("gauche"));
        w.run("window:focus-pane-on-left");
        w.run("core:save");
        QVERIFY(readFile(w.files.a).contains("gauche"));
        // ctrl-tab reste dans la colonne.
        w.window.openFile(w.files.c);
        QCOMPARE(w.columns->left()->count(), 2);
        w.run("pane:show-next-recently-used-item");
        QCOMPARE(w.columns->currentEditor(), w.a);
        w.columns->left()->endRecentCycle();
        // Fermer les onglets de gauche : le curseur passe à l'autre colonne, le menu ☰ reste.
        w.run("tree-view:toggle");
        w.run("core:close");
        w.run("core:close");
        QVERIFY(!w.columns->right());
        QCOMPARE(w.columns->currentEditor(), w.b);
        QTRY_VERIFY(w.b->hasFocus());
        QVERIFY(w.window.menuButton()->isVisible());
        QVERIFY(w.columns->left()->isAncestorOf(w.window.menuButton()));
    }

    void projetEntier()
    {
        Window w;
        QVERIFY(w.open());
        // Remplacer dans le projet : texte des éditeurs des deux côtés.
        w.window.search()->setReplaceConfirm([](int, int) { return true; });
        w.window.search()->searchInFolder(w.files.tmp.path());
        w.window.findBar()->findField()->setText(QStringLiteral("deux"));
        w.window.findBar()->replaceField()->setText(QStringLiteral("2"));
        w.run("find-and-replace:replace-all");
        QTRY_COMPARE(w.a->text(), QStringLiteral("un\n2\n"));
        QTRY_COMPARE(w.b->text(), QStringLiteral("un\n2\n"));
        // Renommé pendant qu'il est dans la colonne inactive.
        w.run("window:focus-pane-on-right");
        w.window.fileActions()->setNameAsker([](const QString &, const QString &) { return QStringLiteral("z.txt"); });
        w.window.fileActions()->rename(w.files.a);
        QCOMPARE(w.a->displayName(), QStringLiteral("z.txt"));
        QVERIFY(w.columns->left()->tabText(0).startsWith(QStringLiteral("z.txt")));
        // Modifié sur le disque dans la colonne inactive : relu.
        w.run("window:focus-pane-on-left");
        QVERIFY(w.columns->save(w.b));
        w.window.fileSync()->watcher()->setDelay(20);
        w.files.make("b.txt", "disque\n");
        QTRY_COMPARE(w.b->text(), QStringLiteral("disque\n"));
    }

    // La marge Git suit les deux colonnes, y compris un onglet déplacé.
    void margeGit()
    {
        Window w;
        const auto git = [&w](const QStringList &args) {
            QProcess p;
            p.setProcessEnvironment([] {
                QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
                env.insert(QStringLiteral("GIT_CONFIG_GLOBAL"), QStringLiteral("/dev/null"));
                env.insert(QStringLiteral("GIT_CONFIG_SYSTEM"), QStringLiteral("/dev/null"));
                return env;
            }());
            p.start(QStringLiteral("git"), QStringList{QStringLiteral("-C"), w.files.tmp.path()} + args);
            return p.waitForFinished(10000) && p.exitCode() == 0;
        };
        QVERIFY(git({QStringLiteral("init"), QStringLiteral("-q")}));
        QVERIFY(git({QStringLiteral("add"), QStringLiteral("a.txt"), QStringLiteral("b.txt")}));
        QVERIFY(w.open());
        w.a->append(QStringLiteral("trois\n"));
        w.b->append(QStringLiteral("trois\n"));
        QTRY_COMPARE(w.a->changes().size(), 1);
        QTRY_COMPARE(w.b->changes().size(), 1);
        // Indexé : la marque disparaît aussi dans la colonne inactive.
        QVERIFY(w.columns->save(w.a));
        QVERIFY(git({QStringLiteral("add"), QStringLiteral("a.txt")}));
        w.window.gitRepository()->refresh();
        QTRY_COMPARE(w.a->changes().size(), 0);
        QCOMPARE(w.b->changes().size(), 1);
        w.window.openFile(w.files.c);
        w.columns->openBeside(w.files.b);
        QCOMPARE(w.columns->columnOf(w.b), w.columns->left());
        w.b->append(QStringLiteral("quatre\n"));
        QTRY_COMPARE(w.b->changes().size(), 1);
        QTRY_COMPARE(w.b->changes().first().newCount, 2);
    }

    // Page de droite, à côté des deux colonnes : elles se serrent mais restent.
    void terminalADroite()
    {
        Window w;
        QVERIFY(w.open());
        w.run("terminal:toggle");
        const TerminalPanel *panel = w.window.terminalPanel();
        QVERIFY(panel && panel->isVisible());
        const EditorTabs *right = w.columns->right();
        QVERIFY(right && w.columns->left()->isVisible());
        QVERIFY(panel->mapTo(&w.window, QPoint(0, 0)).x() >= right->mapTo(&w.window, QPoint(right->width(), 0)).x());
        QVERIFY(w.columns->left()->width() >= EditorColumns::MinWidth);
        QVERIFY(right->width() >= EditorColumns::MinWidth);
        QCOMPARE(w.columns->active(), right);   // le terminal ne change pas la colonne active
        w.run("terminal:toggle");
        QTRY_VERIFY(w.b->hasFocus());
    }

    void fenetrePetite()
    {
        Window w;
        QVERIFY(w.open());
        w.window.resize(w.window.minimumSizeHint());
        QTest::qWait(50);
        QVERIFY(w.columns->left()->width() >= EditorColumns::MinWidth);
        QVERIFY(w.columns->right()->width() >= EditorColumns::MinWidth);
        const EditorTabs *right = w.columns->right();
        QVERIFY(right->mapTo(&w.window, QPoint(right->width(), 0)).x() <= w.window.width());
    }
};

QTEST_MAIN(TestEditorColumns)
#include "tst_editorcolumns.moc"
