// Tests de MultiCursor : occurrences (ctrl-d, alt-f3, ctrl-k ctrl-d, ctrl-u),
// curseurs sur les lignes voisines, échap, saisie et collage sur plusieurs sélections,
// ctrl-clic, et vraies frappes dans la fenêtre (touches retirées de Scintilla).

#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/MultiCursor.h"

#include <QAction>
#include <QMainWindow>
#include <Qsci/qscicommandset.h>

#include <QApplication>
#include <QClipboard>
#include <QTemporaryDir>
#include <QTest>

using Range = MultiCursor::Range;

namespace {

// Textes sélectionnés, dans l'ordre du document.
QStringList selectedTexts(const QsciScintilla &e)
{
    QList<Range> list = MultiCursor::ranges(&e);
    std::sort(list.begin(), list.end(), [](const Range &a, const Range &b) { return a.start() < b.start(); });
    QStringList texts;
    for (const Range &r : list)
        texts << e.text(static_cast<int>(r.start()), static_cast<int>(r.end()));
    return texts;
}

QList<long> caretPositions(const QsciScintilla &e)
{
    QList<long> list;
    for (const Range &r : MultiCursor::ranges(&e))
        list << r.caret;
    std::sort(list.begin(), list.end());
    return list;
}

void setCarets(QsciScintilla &e, const QList<long> &positions)
{
    QList<Range> list;
    for (long p : positions)
        list << Range{p, p};
    MultiCursor::setRanges(&e, list, 0);
}

} // namespace

class TestMultiCursor : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void selectNextDepuisUnCurseur()
    {
        EditorTab e;
        e.setText(QStringLiteral("foo bar foobar foo\nfoo"));
        MultiCursor *mc = e.multiCursor();
        setCarets(e, {1});
        mc->selectNext();   // le mot sous le curseur
        QCOMPARE(selectedTexts(e), QStringList{QStringLiteral("foo")});
        QCOMPARE(MultiCursor::ranges(&e).size(), 1);
        mc->selectNext();   // mot entier : « foobar » est sauté
        QCOMPARE(MultiCursor::ranges(&e).size(), 2);
        QCOMPARE(MultiCursor::ranges(&e).last(), (Range{15, 18}));
        QCOMPARE(MultiCursor::mainIndex(&e), 1);
        mc->selectNext();
        mc->selectNext();   // plus d'autre occurrence : rien ne change
        QCOMPARE(MultiCursor::ranges(&e).size(), 3);
    }

    void selectNextDepuisUneSelection()
    {
        EditorTab e;
        e.setText(QStringLiteral("foo bar foobar foo"));
        MultiCursor::setRanges(&e, {Range{0, 3}}, 0);
        e.multiCursor()->selectNext();   // partie de mot acceptée
        QCOMPARE(MultiCursor::ranges(&e).last(), (Range{8, 11}));
    }

    void selectAllEtUndo()
    {
        EditorTab e;
        e.setText(QStringLiteral("x = x + xx + x"));
        setCarets(e, {0});
        MultiCursor *mc = e.multiCursor();
        mc->selectAll();
        QCOMPARE(selectedTexts(e), QStringList(3, QStringLiteral("x")));
        mc->undoSelection();
        QCOMPARE(MultiCursor::ranges(&e).size(), 2);
        mc->undoSelection();
        QCOMPARE(MultiCursor::ranges(&e).size(), 1);
        mc->undoSelection();   // pile vide : la dernière sélection reste
        QCOMPARE(MultiCursor::ranges(&e).size(), 1);
        QCOMPARE(MultiCursor::ranges(&e).first(), (Range{0, 1}));
    }

    void undoRendLaPrincipalePrecedente()
    {
        EditorTab e;
        e.setText(QStringLiteral("a a a a"));
        setCarets(e, {0});
        MultiCursor *mc = e.multiCursor();
        mc->selectNext();
        mc->selectNext();
        mc->selectNext();
        QCOMPARE(MultiCursor::ranges(&e).size(), 3);
        mc->undoSelection();
        QCOMPARE(MultiCursor::ranges(&e).size(), 2);
        const Range main = MultiCursor::ranges(&e).at(MultiCursor::mainIndex(&e));
        QCOMPARE(main, (Range{2, 3}));
    }

    void skipNext()
    {
        EditorTab e;
        e.setText(QStringLiteral("ab ab ab"));
        setCarets(e, {0});
        MultiCursor *mc = e.multiCursor();
        mc->selectNext();
        mc->selectNext();   // ab ab
        mc->skipNext();     // la 2e est remplacée par la 3e
        QCOMPARE(MultiCursor::ranges(&e).size(), 2);
        QCOMPARE(caretPositions(e), (QList<long>{2, 8}));
        mc->undoSelection();
        QCOMPARE(MultiCursor::ranges(&e).size(), 1);
    }

    void curseursSurLesLignesVoisines()
    {
        EditorTab e;
        e.setText(QStringLiteral("abcdef\nab\nabcdef\nabcdef"));
        setCarets(e, {4});
        MultiCursor *mc = e.multiCursor();
        mc->addSelectionBelow();   // la ligne « ab » est trop courte : sautée
        QCOMPARE(caretPositions(e), (QList<long>{4, 14}));
        mc->addSelectionBelow();
        QCOMPARE(caretPositions(e), (QList<long>{4, 14, 21}));
        mc->addSelectionBelow();   // plus de ligne
        QCOMPARE(MultiCursor::ranges(&e).size(), 3);
        mc->undoSelection();
        QCOMPARE(caretPositions(e), (QList<long>{4, 14}));

        setCarets(e, {e.text().indexOf(QStringLiteral("ab\n")) + 1});   // colonne 1 de « ab »
        mc->addSelectionAbove();
        QCOMPARE(caretPositions(e), (QList<long>{1, 8}));
        mc->addSelectionAbove();   // déjà en haut
        QCOMPARE(MultiCursor::ranges(&e).size(), 2);
    }

    void colonneVisuelleAvecTabulations()
    {
        EditorTab e;
        e.setTabWidth(4);
        e.setText(QStringLiteral("\tx\n    y"));
        setCarets(e, {1});   // après la tabulation : colonne 4
        e.multiCursor()->addSelectionBelow();
        QCOMPARE(caretPositions(e), (QList<long>{1, 7}));
    }

    void consolidateGardeLaPremiere()
    {
        EditorTab e;
        e.setText(QStringLiteral("a a a"));
        setCarets(e, {0});
        MultiCursor *mc = e.multiCursor();
        mc->selectNext();
        mc->selectNext();
        mc->selectNext();
        mc->consolidate();
        QCOMPARE(MultiCursor::ranges(&e), (QList<Range>{{0, 1}}));
        mc->undoSelection();   // pile vidée
        QCOMPARE(MultiCursor::ranges(&e).size(), 1);
    }

    void saisieSurToutesLesSelections()
    {
        EditorTab e;
        e.setText(QStringLiteral("a\nb\nc"));
        setCarets(e, {0, 2, 4});
        QTest::keyClicks(&e, QStringLiteral("- "));
        QCOMPARE(e.text(), QStringLiteral("- a\n- b\n- c"));
        e.undo();   // une seule action d'annulation… ou une par touche : le texte d'origine revient
        while (e.isUndoAvailable())
            e.undo();
        QCOMPARE(e.text(), QStringLiteral("a\nb\nc"));
    }

    void copierCollerUneLigneParSelection()
    {
        EditorTab e;
        e.setText(QStringLiteral("un deux trois\n\n\n"));
        MultiCursor::setRanges(&e, {Range{0, 2}, Range{3, 7}, Range{8, 13}}, 0);
        MultiCursor *mc = e.multiCursor();
        mc->copy();
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("un\ndeux\ntrois"));

        setCarets(e, {14, 15, 16});
        mc->paste();
        QCOMPARE(e.text(), QStringLiteral("un deux trois\nun\ndeux\ntrois"));
        QCOMPARE(caretPositions(e), (QList<long>{16, 21, 27}));
        e.undo();   // une seule action
        QCOMPARE(e.text(), QStringLiteral("un deux trois\n\n\n"));

        // Nombre de lignes différent : le texte entier à chaque curseur.
        QApplication::clipboard()->setText(QStringLiteral("ab"));
        setCarets(e, {14, 15});
        mc->paste();
        QCOMPARE(e.text(), QStringLiteral("un deux trois\nab\nab\n"));
    }

    void couperPlusieursSelections()
    {
        EditorTab e;
        e.setText(QStringLiteral("a1 b2 c3"));
        MultiCursor::setRanges(&e, {Range{0, 2}, Range{6, 8}}, 0);
        e.multiCursor()->cut();
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("a1\nc3"));
        QCOMPARE(e.text(), QStringLiteral(" b2 "));
        QCOMPARE(caretPositions(e), (QList<long>{0, 4}));
    }

    void ctrlClicAjouteUnCurseur()
    {
        EditorTab e;
        e.resize(400, 200);
        e.setText(QStringLiteral("abcdef\nabcdef"));
        e.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e));
        setCarets(e, {1});
        auto point = [&e](long pos) {
            return QPoint(static_cast<int>(e.SendScintilla(QsciScintillaBase::SCI_POINTXFROMPOSITION, 0UL, pos)) + 1,
                          static_cast<int>(e.SendScintilla(QsciScintillaBase::SCI_POINTYFROMPOSITION, 0UL, pos)) + 3);
        };
        QTest::mouseClick(e.viewport(), Qt::LeftButton, Qt::ControlModifier, point(10));
        QCOMPARE(caretPositions(e), (QList<long>{1, 10}));
        QTest::mouseClick(e.viewport(), Qt::LeftButton, Qt::ControlModifier, point(4), 600);
        QCOMPARE(caretPositions(e), (QList<long>{1, 4, 10}));
        e.multiCursor()->undoSelection();   // ctrl-u : le dernier ajouté part
        QCOMPARE(caretPositions(e), (QList<long>{1, 10}));
        QTest::mouseClick(e.viewport(), Qt::LeftButton, Qt::ControlModifier, point(4), 600);
        QTest::keyClicks(&e, QStringLiteral("_"));   // saisie aux trois curseurs
        QCOMPARE(e.text(), QStringLiteral("a_bcd_ef\nabc_def"));
        // ctrl-clic sur un curseur existant : retiré.
        QTest::mouseClick(e.viewport(), Qt::LeftButton, Qt::ControlModifier, point(2), 600);
        QCOMPARE(caretPositions(e), (QList<long>{6, 13}));
        QTest::mouseClick(e.viewport(), Qt::LeftButton, Qt::NoModifier, point(3), 600);   // clic simple
        QCOMPARE(caretPositions(e), (QList<long>{3}));
    }

    void touchesRetireesDeScintilla()
    {
        EditorTab e;
        const int ctrlD = QKeyCombination(Qt::ControlModifier, Qt::Key_D).toCombined();
        const int esc = QKeyCombination(Qt::Key_Escape).toCombined();
        QVERIFY(e.standardCommands()->boundTo(ctrlD));   // Scintilla : dupliquer la sélection
        QVERIFY(e.standardCommands()->boundTo(esc));
        e.setReservedKeys({QKeySequence(QStringLiteral("Ctrl+D, Down")), QKeySequence(Qt::Key_Escape)});
        QVERIFY(!e.standardCommands()->boundTo(ctrlD));
        QVERIFY(!e.standardCommands()->boundTo(esc));
        QVERIFY(e.standardCommands()->boundTo(Qt::Key_Down));   // suite de séquence : gardée
        e.setReservedKeys({});   // touches rendues
        QVERIFY(e.standardCommands()->boundTo(ctrlD));
        QVERIFY(e.standardCommands()->boundTo(esc));
    }

    // Suite d'une séquence : au raccourci seul, même si Scintilla connaît la touche.
    void suiteDeSequence()
    {
        QMainWindow window;
        auto *e = new EditorTab(&window);
        window.setCentralWidget(e);
        e->setText(QStringLiteral("foo\nbar"));
        const QKeySequence seq(QStringLiteral("Ctrl+K, Ctrl+D"));
        int triggered = 0;
        auto *action = new QAction(&window);
        action->setShortcut(seq);
        connect(action, &QAction::triggered, &window, [&triggered] { ++triggered; });
        window.addAction(action);
        e->setReservedKeys({seq});
        window.show();
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window))
            QSKIP("fenêtre non activable sur cette plateforme");
        e->setFocus();
        QTest::keyClick(e, Qt::Key_K, Qt::ControlModifier);
        QTest::keyClick(e, Qt::Key_D, Qt::ControlModifier);
        QCOMPARE(triggered, 1);
        QCOMPARE(e->text(), QStringLiteral("foo\nbar"));   // pas de duplication
    }

    // Vraies frappes dans la fenêtre : ctrl-d, ctrl-u, alt-shift-bas, échap atteignent
    // les commandes et non les raccourcis internes de Scintilla.
    void frappesDansLaFenetre()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        EditorTab *e = window.editorTabs()->newFile();
        e->setText(QStringLiteral("foo foo foo\nbar"));
        window.show();
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window))
            QSKIP("fenêtre non activable sur cette plateforme");
        e->setFocus();
        setCarets(*e, {0});

        QTest::keyClick(e, Qt::Key_D, Qt::ControlModifier);
        QTest::keyClick(e, Qt::Key_D, Qt::ControlModifier);
        QCOMPARE(e->text(), QStringLiteral("foo foo foo\nbar"));   // pas de duplication
        QCOMPARE(MultiCursor::ranges(e).size(), 2);
        QTest::keyClick(e, Qt::Key_U, Qt::ControlModifier);
        QCOMPARE(MultiCursor::ranges(e).size(), 1);
        QCOMPARE(e->text(), QStringLiteral("foo foo foo\nbar"));   // pas de minuscules
        QTest::keyClick(e, Qt::Key_F3, Qt::AltModifier);
        QCOMPARE(MultiCursor::ranges(e).size(), 3);
        QTest::keyClick(e, Qt::Key_Escape);
        QCOMPARE(MultiCursor::ranges(e).size(), 1);

        setCarets(*e, {1});
        QTest::keyClick(e, Qt::Key_Down, Qt::AltModifier | Qt::ShiftModifier);   // pas de rectangle
        QCOMPARE(caretPositions(*e), (QList<long>{1, 13}));
        QTest::keyClick(e, Qt::Key_X);
        QCOMPARE(e->text(), QStringLiteral("fxoo foo foo\nbxar"));
    }
};

QTEST_MAIN(TestMultiCursor)
#include "tst_multicursor.moc"
