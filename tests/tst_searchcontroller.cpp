// Tests de SearchController dans la fenêtre : aperçu des remplacements du fichier
// courant (ouvert dès la saisie, suivi du texte), clic sur une occurrence, recherche
// dans un dossier (clic droit dans l'arborescence, ctrl-shift-f), texte non enregistré
// des onglets, tout remplacer sur le disque et dans les onglets (annulable).

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "app/SearchController.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "project/FileTree.h"
#include "ui/FindBar.h"
#include "ui/SearchResultsView.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileSystemModel>
#include <QLineEdit>
#include <QMenu>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

namespace {

void write(const QDir &dir, const QString &name, const QByteArray &bytes)
{
    QVERIFY(dir.mkpath(QFileInfo(dir.filePath(name)).path()));
    QFile f(dir.filePath(name));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

QByteArray read(const QDir &dir, const QString &name)
{
    QFile f(dir.filePath(name));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QString selected(QsciScintilla *e)
{
    return e->text(static_cast<int>(e->SendScintilla(QsciScintillaBase::SCI_GETSELECTIONSTART)),
                   static_cast<int>(e->SendScintilla(QsciScintillaBase::SCI_GETSELECTIONEND)));
}

} // namespace

class TestSearchController : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_config;

private Q_SLOTS:
    void apercuDuFichierCourant()
    {
        MainWindow window(m_config.filePath(QStringLiteral("config.json")));
        EditorTab *e = window.editorTabs()->newFile();
        e->setText(QStringLiteral("un deux\nun trois\nquatre"));
        FindBar *bar = window.findBar();
        SearchResultsView *view = window.searchResults();
        bar->showFind();
        bar->setPattern(QStringLiteral("un"));
        QVERIFY(view->isHidden());   // pas encore de remplacement

        QTest::keyClicks(bar->replaceField(), QStringLiteral("1"));
        QVERIFY(!view->isHidden());   // ouverte dès la saisie
        QCOMPARE(window.search()->mode(), SearchController::Mode::File);
        QCOMPARE(view->hitCount(), 2);
        QCOMPARE(view->displayedText(0, 1), QStringLiteral("[un→1] trois"));
        QCOMPARE(view->summary(), QStringLiteral("2 occurrences dans 1 fichier"));

        // Le texte change : l'aperçu suit.
        e->SendScintilla(QsciScintillaBase::SCI_INSERTTEXT, 0UL, "un ");
        QTRY_COMPARE(view->hitCount(), 3);
        // Le motif et les options aussi.
        bar->toggleWholeWord();
        bar->setPattern(QStringLiteral("deu"));
        QCOMPARE(view->hitCount(), 0);
        QCOMPARE(view->summary(), QStringLiteral("Aucun résultat"));
        bar->setPattern(QStringLiteral("un"));
        QCOMPARE(view->hitCount(), 3);

        // Clic sur une occurrence : sélectionnée dans l'éditeur.
        window.search()->activateHit(0, 2);
        QCOMPARE(e->SendScintilla(QsciScintillaBase::SCI_GETSELECTIONSTART), 11L);
        QCOMPARE(selected(e), QStringLiteral("un"));

        // « Tout remplacer » de la page = celui de la barre.
        Q_EMIT view->replaceAllRequested();
        QCOMPARE(e->text(), QStringLiteral("1 1 deux\n1 trois\nquatre"));
        QCOMPARE(view->summary(), QStringLiteral("Aucun résultat"));
        // Fermer la barre ferme l'aperçu.
        bar->closeBar();
        QVERIFY(view->isHidden());
        QCOMPARE(window.search()->mode(), SearchController::Mode::None);
    }

    void rechercheDansUnDossier()
    {
        QTemporaryDir tmp;
        QDir dir(tmp.path());
        write(dir, QStringLiteral("src/a.txt"), "foo=1\nbar\n");
        write(dir, QStringLiteral("src/sub/b.txt"), "\xc3\xa9t\xc3\xa9 foo=2\n");   // « été » avant l'occurrence
        write(dir, QStringLiteral("src/ouvert.txt"), "rien\n");
        write(dir, QStringLiteral("hors.txt"), "foo=3\n");

        MainWindow window(m_config.filePath(QStringLiteral("config.json")));
        window.openProject(dir.path());
        // Fichier ouvert, modifié sans être enregistré : c'est son texte qui compte.
        EditorTab *open = window.editorTabs()->openFile(dir.filePath(QStringLiteral("src/ouvert.txt")));
        QVERIFY(open);
        open->setText(QStringLiteral("x foo=4\n"));

        // Clic droit sur « src » dans l'arborescence.
        FileTree *tree = window.fileTree();
        const QModelIndex src = tree->indexOf(dir.filePath(QStringLiteral("src")));
        const std::unique_ptr<QMenu> menu = tree->contextMenuFor(src);
        QCOMPARE(menu->actions().size(), 1);
        menu->actions().first()->trigger();
        FindBar *bar = window.findBar();
        QVERIFY(!bar->isHidden());
        QCOMPARE(bar->scope(), FindBar::Scope::Folder);
        QCOMPARE(bar->folder(), dir.filePath(QStringLiteral("src")));
        // Clic droit sur un fichier : son dossier.
        const QModelIndex file = tree->indexOf(dir.filePath(QStringLiteral("hors.txt")));
        QSignalSpy requested(tree, &FileTree::searchInFolderRequested);
        tree->contextMenuFor(file)->actions().first()->trigger();
        QCOMPARE(requested.takeFirst().at(0).toString(), dir.path());
        bar->showFindInFolder(dir.filePath(QStringLiteral("src")));

        // Saisie du motif : rien n'est cherché avant entrée.
        SearchResultsView *view = window.searchResults();
        bar->toggleRegex();
        QTest::keyClicks(bar->findField(), QStringLiteral("foo=(\\d)"));
        QVERIFY(view->isHidden());
        QTest::keyClick(bar->findField(), Qt::Key_Return);
        QVERIFY(!view->isHidden());
        QTRY_COMPARE(view->summary(), QStringLiteral("3 occurrences dans 3 fichiers"));
        QCOMPARE(bar->statusText(), QStringLiteral("3 occurrences dans 3 fichiers"));
        QStringList names;
        for (const FileHits &f : view->files())
            names << f.displayName;
        QCOMPARE(names, (QStringList{QStringLiteral("a.txt"), QStringLiteral("ouvert.txt"), QStringLiteral("sub/b.txt")}));

        // Remplacement saisi : aperçu, sans relancer la recherche.
        QTest::keyClicks(bar->replaceField(), QStringLiteral("bar=$1$1"));
        QCOMPARE(view->displayedText(2, 0), QStringLiteral("été [foo=2→bar=22]"));

        // Clic sur l'occurrence de b.txt : ouvert et sélectionné (positions UTF-8).
        window.search()->activateHit(2, 0);
        EditorTab *b = window.editorTabs()->currentEditor();
        QCOMPARE(QFileInfo(b->filePath()).fileName(), QStringLiteral("b.txt"));
        QCOMPARE(selected(b), QStringLiteral("foo=2"));

        // Tout remplacer, refusé puis accepté.
        int asked = 0;
        bool accept = false;
        window.search()->setReplaceConfirm([&](int hits, int files) {
            ++asked;
            return accept && hits == 3 && files == 3;
        });
        QTest::keyClick(bar->findField(), Qt::Key_Return, Qt::ControlModifier);
        QCOMPARE(asked, 1);
        QCOMPARE(read(dir, QStringLiteral("src/a.txt")), QByteArray("foo=1\nbar\n"));
        accept = true;
        Q_EMIT view->replaceAllRequested();
        QCOMPARE(asked, 2);
        QCOMPARE(read(dir, QStringLiteral("src/a.txt")), QByteArray("bar=11\nbar\n"));
        QCOMPARE(read(dir, QStringLiteral("hors.txt")), QByteArray("foo=3\n"));   // hors du dossier
        // Fichiers ouverts : remplacés dans l'onglet (pas sur le disque), annulable.
        QCOMPARE(open->text(), QStringLiteral("x bar=44\n"));
        QCOMPARE(read(dir, QStringLiteral("src/ouvert.txt")), QByteArray("rien\n"));
        QCOMPARE(b->text(), QStringLiteral("été bar=22\n"));
        QVERIFY(b->isModified());
        b->undo();
        QCOMPARE(b->text(), QStringLiteral("été foo=2\n"));
        // La recherche est relancée : le résumé dit ce qui a été fait, puis ce qui reste
        // (l'annulation est venue après la relance).
        QTRY_COMPARE(view->summary(),
                     QStringLiteral("Remplacé : 3 occurrences dans 3 fichiers — plus rien à remplacer"));
        QCOMPARE(bar->statusText(), QStringLiteral("Remplacé : 3 occurrences dans 3 fichiers"));

        // Fermer la barre garde les résultats d'un dossier ; × de la page les ferme.
        bar->closeBar();
        QVERIFY(!view->isHidden());
        Q_EMIT view->closeRequested();
        QVERIFY(view->isHidden());
    }

    // Régression : « Tout remplacer » sans avoir lancé la recherche (entrée) ne faisait rien.
    void toutRemplacerSansRechercheAvant()
    {
        QTemporaryDir tmp;
        QDir dir(tmp.path());
        write(dir, QStringLiteral("a.txt"), "un deux un\n");
        write(dir, QStringLiteral("b/c.txt"), "un\n");
        MainWindow window(m_config.filePath(QStringLiteral("config.json")));
        int asked = 0;
        QList<std::pair<int, int>> confirmed;   // (occurrences, fichiers) de chaque demande
        window.search()->setReplaceConfirm([&](int hits, int files) {
            ++asked;
            confirmed << std::pair{hits, files};
            return true;
        });
        QSignalSpy messages(window.search(), &SearchController::message);
        FindBar *bar = window.findBar();
        bar->showFindInFolder(dir.path());
        QTest::keyClicks(bar->findField(), QStringLiteral("un"));
        QTest::keyClicks(bar->replaceField(), QStringLiteral("1"));
        QTest::keyClick(bar->replaceField(), Qt::Key_Return, Qt::ControlModifier);
        QTRY_COMPARE(read(dir, QStringLiteral("a.txt")), QByteArray("1 deux 1\n"));
        QCOMPARE(read(dir, QStringLiteral("b/c.txt")), QByteArray("1\n"));
        QCOMPARE(confirmed, (QList<std::pair<int, int>>{{3, 2}}));

        // Motif changé après la recherche : recherche refaite avant de remplacer.
        bar->setPattern(QStringLiteral("deux"));
        bar->setReplacement(QStringLiteral("2"));
        window.search()->replaceInFolder();
        QTRY_COMPARE(read(dir, QStringLiteral("a.txt")), QByteArray("1 2 1\n"));
        QCOMPARE(confirmed.last(), (std::pair{1, 1}));

        // Plus rien à remplacer : on le dit.
        messages.clear();
        window.search()->replaceInFolder();
        QTRY_VERIFY(!messages.isEmpty());
        QCOMPARE(messages.last().at(0).toString(), QStringLiteral("Rien à remplacer : aucune occurrence"));
        QCOMPARE(bar->statusText(), QStringLiteral("Rien à remplacer : aucune occurrence"));
        QCOMPARE(asked, 2);
    }

    // Lien vers un fichier du projet : sa cible est remplacée pour elle-même ; le lien
    // n'est pas une erreur (pas de « Remplacement incomplet »).
    void toutRemplacerAvecUnLien()
    {
        QTemporaryDir tmp;
        QDir dir(tmp.path());
        write(dir, QStringLiteral("a.txt"), "un\n");
        QVERIFY(QFile::link(QStringLiteral("a.txt"), dir.filePath(QStringLiteral("lien.txt"))));
        MainWindow window(m_config.filePath(QStringLiteral("config.json")));
        QList<std::pair<int, int>> confirmed;
        window.search()->setReplaceConfirm([&](int hits, int files) {
            confirmed << std::pair{hits, files};
            return true;
        });
        QSignalSpy errors(window.search(), &SearchController::errorOccurred);
        QTimer closer;   // une boîte d'erreur modale ne bloque pas le test
        connect(&closer, &QTimer::timeout, [] {
            if (QWidget *modal = QApplication::activeModalWidget())
                modal->close();
        });
        closer.start(50);
        FindBar *bar = window.findBar();
        bar->showFindInFolder(dir.path());
        bar->setPattern(QStringLiteral("un"));
        bar->setReplacement(QStringLiteral("1"));
        window.search()->replaceInFolder();
        QTRY_COMPARE(read(dir, QStringLiteral("a.txt")), QByteArray("1\n"));
        QVERIFY(QFileInfo(dir.filePath(QStringLiteral("lien.txt"))).isSymLink());
        QCOMPARE(confirmed, (QList<std::pair<int, int>>{{1, 1}}));   // le lien n'est pas compté
        QCOMPARE(errors.count(), 0);
    }

    // Régression : avec l'aperçu ctrl-f ouvert, « Tout remplacer » en portée dossier
    // remplaçait dans le fichier courant.
    void toutRemplacerApresUnApercu()
    {
        QTemporaryDir tmp;
        QDir dir(tmp.path());
        write(dir, QStringLiteral("a.txt"), "un\n");
        MainWindow window(m_config.filePath(QStringLiteral("config.json")));
        window.search()->setReplaceConfirm([](int, int) { return true; });
        EditorTab *e = window.editorTabs()->newFile();
        e->setText(QStringLiteral("un un"));
        FindBar *bar = window.findBar();
        bar->showFind();
        bar->setPattern(QStringLiteral("un"));
        QTest::keyClicks(bar->replaceField(), QStringLiteral("1"));
        QCOMPARE(window.search()->mode(), SearchController::Mode::File);

        bar->showFindInFolder(dir.path());
        QVERIFY(window.commands()->run(QStringLiteral("find-and-replace:replace-all")));
        QTRY_COMPARE(read(dir, QStringLiteral("a.txt")), QByteArray("1\n"));
        QCOMPARE(e->text(), QStringLiteral("un un"));   // fichier courant intact
    }

    void dossierIntrouvableEtRegexInvalide()
    {
        MainWindow window(m_config.filePath(QStringLiteral("config.json")));
        FindBar *bar = window.findBar();
        bar->showFindInFolder(QStringLiteral("/nexiste/pas"));
        bar->setPattern(QStringLiteral("x"));
        window.search()->runFolderSearch();
        QCOMPARE(bar->statusText(), QStringLiteral("Dossier introuvable"));
        QVERIFY(window.searchResults()->isHidden());
        QTemporaryDir tmp;
        bar->folderField()->setText(tmp.path());
        bar->toggleRegex();
        bar->setPattern(QStringLiteral("(x"));
        QCOMPARE(bar->statusText(), QStringLiteral("Regex invalide"));
        window.search()->runFolderSearch();
        QVERIFY(window.searchResults()->isHidden());
    }

    void remplacerDansUnEditeur()
    {
        EditorTab e;
        e.setText(QStringLiteral("é=1 é=2"));
        e.SendScintilla(QsciScintillaBase::SCI_EMPTYUNDOBUFFER);
        const SearchPattern sp(TextSearch::Options{QStringLiteral("(\\w)=(\\d)"), false, false, true});
        QCOMPARE(SearchController::replaceInEditor(&e, sp, QStringLiteral("$2=$1")), 2);
        QCOMPARE(e.text(), QStringLiteral("1=é 2=é"));
        e.undo();
        QCOMPARE(e.text(), QStringLiteral("é=1 é=2"));
        QVERIFY(!e.isUndoAvailable());
        QCOMPARE(SearchController::positionOf(&e, 0, e.text(), 4), 5L);   // « é » = 2 octets
        QCOMPARE(SearchController::positionOf(&e, 0, e.text(), 99), 9L);  // bornée à la ligne
    }

    // Vraie frappe : ctrl-shift-f ouvre la barre sur le dossier du projet.
    void ctrlShiftF()
    {
        QTemporaryDir tmp;
        MainWindow window(m_config.filePath(QStringLiteral("config.json")));
        window.openProject(tmp.path());
        EditorTab *e = window.editorTabs()->newFile();
        window.show();
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window))
            QSKIP("fenêtre non activable sur cette plateforme");
        e->setFocus();
        QTest::keyClick(e, Qt::Key_F, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(window.findBar()->isVisible());
        QCOMPARE(window.findBar()->scope(), FindBar::Scope::Folder);
        QCOMPARE(window.findBar()->folder(), QDir(tmp.path()).absolutePath());
        QVERIFY(window.findBar()->folderField()->isVisible());
        // ctrl-f revient au fichier courant.
        QTest::keyClick(window.findBar()->findField(), Qt::Key_F, Qt::ControlModifier);
        QCOMPARE(window.findBar()->scope(), FindBar::Scope::File);
        QVERIFY(!window.findBar()->folderField()->isVisible());
    }
};

QTEST_MAIN(TestSearchController)
#include "tst_searchcontroller.moc"
