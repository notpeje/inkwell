// Tests de FindBar : ouverture (motif repris de la sélection), recherche à la frappe,
// suivant / précédent avec reprise, options, compteur, surlignage, remplacement,
// touches des champs (entrée, maj-, alt-, ctrl-entrée) et vraies frappes dans la
// fenêtre (ctrl-f, F3, échap qui ferme la barre avant de réduire les sélections).

#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/MultiCursor.h"
#include "editor/TextSearch.h"
#include "ui/FindBar.h"

#include <QLineEdit>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using Match = TextSearch::Match;

namespace {

Match selection(QsciScintilla &e)
{
    return {e.SendScintilla(QsciScintillaBase::SCI_GETSELECTIONSTART),
            e.SendScintilla(QsciScintillaBase::SCI_GETSELECTIONEND)};
}

void select(QsciScintilla &e, long start, long end)
{
    e.SendScintilla(QsciScintillaBase::SCI_SETSEL, static_cast<unsigned long>(start), end);
}

} // namespace

class TestFindBar : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void ouvertureAvecLaSelection()
    {
        EditorTab e;
        e.setText(QStringLiteral("foo bar foo\nfoo"));
        FindBar bar;
        bar.setEditor(&e);
        QVERIFY(bar.isHidden());
        select(e, 4, 7);
        bar.showFind();
        QVERIFY(!bar.isHidden());
        QCOMPARE(bar.findField()->text(), QStringLiteral("bar"));
        QCOMPARE(bar.statusText(), QStringLiteral("1 sur 1"));
        QCOMPARE(bar.highlightedMatches(), (QList<Match>{{4, 7}}));

        // Sélection sur plusieurs lignes : le motif reste.
        select(e, 0, 13);
        bar.showFind();
        QCOMPARE(bar.findField()->text(), QStringLiteral("bar"));
        // Fermer efface les surlignages.
        bar.closeBar();
        QVERIFY(bar.isHidden());
        QVERIFY(bar.highlightedMatches().isEmpty());
    }

    void rechercheALaFrappe()
    {
        EditorTab e;
        e.setText(QStringLiteral("abc fox foo food"));
        FindBar bar;
        bar.setEditor(&e);
        bar.showFind();
        select(e, 2, 2);
        QTest::keyClicks(bar.findField(), QStringLiteral("fo"));
        QCOMPARE(selection(e), (Match{4, 6}));
        QCOMPARE(bar.statusText(), QStringLiteral("1 sur 3"));
        QTest::keyClicks(bar.findField(), QStringLiteral("o"));   // « foo » : à partir de « fo » trouvé
        QCOMPARE(selection(e), (Match{8, 11}));
        QCOMPARE(bar.statusText(), QStringLiteral("1 sur 2"));
        QCOMPARE(bar.highlightedMatches(), (QList<Match>{{8, 11}, {12, 15}}));
        QTest::keyClicks(bar.findField(), QStringLiteral("x"));
        QCOMPARE(bar.statusText(), QStringLiteral("Aucun résultat"));
        QCOMPARE(selection(e), (Match{8, 11}));   // la sélection ne bouge pas
        QVERIFY(bar.highlightedMatches().isEmpty());
    }

    void suivantPrecedentEtReprise()
    {
        EditorTab e;
        e.setText(QStringLiteral("foo bar foo bar foo"));
        FindBar bar;
        bar.setEditor(&e);
        QSignalSpy messages(&bar, &FindBar::message);
        bar.setPattern(QStringLiteral("foo"));
        select(e, 5, 5);
        QVERIFY(bar.findNext());
        QCOMPARE(selection(e), (Match{8, 11}));
        QVERIFY(bar.findNext());
        QCOMPARE(selection(e), (Match{16, 19}));
        QVERIFY(messages.isEmpty());
        QVERIFY(bar.findNext());
        QCOMPARE(selection(e), (Match{0, 3}));
        QCOMPARE(messages.size(), 1);   // reprise au début
        QVERIFY(bar.findPrevious());
        QCOMPARE(selection(e), (Match{16, 19}));
        QCOMPARE(messages.size(), 2);
        QVERIFY(bar.findPrevious());
        QCOMPARE(selection(e), (Match{8, 11}));
        // Barre fermée : F3 cherche quand même le dernier motif.
        QVERIFY(bar.isHidden());
        bar.setPattern(QStringLiteral("zzz"));
        QVERIFY(!bar.findNext());
        QCOMPARE(selection(e), (Match{8, 11}));
    }

    void occurrencesVidesNeBloquentPas()
    {
        EditorTab e;
        e.setText(QStringLiteral("a\nb\nc"));
        FindBar bar;
        bar.setEditor(&e);
        bar.toggleRegex();
        bar.setPattern(QStringLiteral("^"));
        select(e, 0, 0);
        QVERIFY(bar.findNext());
        QCOMPARE(selection(e), (Match{2, 2}));
        QVERIFY(bar.findNext());
        QCOMPARE(selection(e), (Match{4, 4}));
        QVERIFY(bar.findPrevious());
        QCOMPARE(selection(e), (Match{2, 2}));
    }

    void optionsEtCompteur()
    {
        EditorTab e;
        e.setText(QStringLiteral("Foo foo foobar f(o)"));
        FindBar bar;
        bar.setEditor(&e);
        bar.showFind();
        bar.setPattern(QStringLiteral("foo"));
        QCOMPARE(bar.statusText(), QStringLiteral("3 résultats"));
        bar.toggleCaseSensitive();
        QVERIFY(bar.options().caseSensitive);
        QCOMPARE(bar.statusText(), QStringLiteral("2 résultats"));
        bar.toggleWholeWord();
        QCOMPARE(bar.statusText(), QStringLiteral("1 résultat"));
        bar.toggleCaseSensitive();
        bar.toggleWholeWord();
        bar.toggleRegex();
        bar.setPattern(QStringLiteral("f(o"));
        QCOMPARE(bar.statusText(), QStringLiteral("Regex invalide"));
        QVERIFY(!bar.findNext());
        QCOMPARE(bar.findField()->palette().color(QPalette::Text), Theme::dark().error);
        bar.setPattern(QStringLiteral("f\\(o"));
        QCOMPARE(bar.statusText(), QStringLiteral("1 résultat"));
        QVERIFY(bar.findField()->palette().color(QPalette::Text) != Theme::dark().error);
        // Motif vide : compteur vide.
        bar.setPattern(QString());
        QCOMPARE(bar.statusText(), QString());
    }

    void surlignageSuitLeTexte()
    {
        EditorTab e;
        e.setText(QStringLiteral("ab ab"));
        FindBar bar;
        bar.setEditor(&e);
        bar.showFind();
        bar.setPattern(QStringLiteral("ab"));
        QCOMPARE(bar.highlightedMatches().size(), 2);
        e.SendScintilla(QsciScintillaBase::SCI_INSERTTEXT, 0UL, "abab ");
        QTRY_COMPARE(bar.highlightedMatches().size(), 4);   // occurrences collées : distinctes
        QCOMPARE(bar.statusText(), QStringLiteral("4 résultats"));

        // Changement d'éditeur : surlignage retiré de l'ancien, posé sur le nouveau.
        EditorTab other;
        other.setText(QStringLiteral("xx ab"));
        bar.setEditor(&other);
        QCOMPARE(bar.highlightedMatches(), (QList<Match>{{3, 5}}));
        bar.setEditor(&e);
        QCOMPARE(bar.highlightedMatches().size(), 4);
        bar.setEditor(&other);
        bar.setEditor(nullptr);
        QCOMPARE(bar.statusText(), QString());
    }

    void selectionCommeMotif()
    {
        EditorTab e;
        e.setText(QStringLiteral("a.b x a.b y a.b"));
        FindBar bar;
        bar.setEditor(&e);
        select(e, 8, 8);   // devant le « b » du deuxième « a.b »
        QVERIFY(bar.findNextSelected());   // mot sous le curseur
        QCOMPARE(bar.findField()->text(), QStringLiteral("b"));
        QCOMPARE(selection(e), (Match{14, 15}));
        select(e, 6, 9);
        bar.toggleRegex();
        bar.useSelectionAsFindPattern();
        QCOMPARE(bar.findField()->text(), QStringLiteral("a\\.b"));   // échappé en mode regex
        QVERIFY(bar.findPreviousSelected());
        QCOMPARE(selection(e), (Match{0, 3}));
        select(e, 4, 5);
        bar.useSelectionAsReplacePattern();
        QCOMPARE(bar.replaceField()->text(), QStringLiteral("x"));
    }

    void remplacer()
    {
        EditorTab e;
        e.setText(QStringLiteral("un deux un trois un"));
        FindBar bar;
        bar.setEditor(&e);
        bar.showReplace();
        bar.setPattern(QStringLiteral("un"));
        bar.setReplacement(QStringLiteral("1"));
        select(e, 0, 0);
        // Pas d'occurrence sélectionnée : va d'abord à la première.
        QVERIFY(bar.replaceNext());
        QCOMPARE(e.text(), QStringLiteral("un deux un trois un"));
        QCOMPARE(selection(e), (Match{0, 2}));
        QVERIFY(bar.replaceNext());
        QCOMPARE(e.text(), QStringLiteral("1 deux un trois un"));
        QCOMPARE(selection(e), (Match{7, 9}));
        QCOMPARE(bar.statusText(), QStringLiteral("1 sur 2"));

        QSignalSpy messages(&bar, &FindBar::message);
        QCOMPARE(bar.replaceAll(), 2);
        QCOMPARE(e.text(), QStringLiteral("1 deux 1 trois 1"));
        QCOMPARE(messages.takeFirst().at(0).toString(), QStringLiteral("2 remplacements"));
        QCOMPARE(bar.statusText(), QStringLiteral("Aucun résultat"));
        e.undo();   // tout remplacer : une seule annulation
        QCOMPARE(e.text(), QStringLiteral("1 deux un trois un"));

        // Regex et groupes.
        bar.toggleRegex();
        bar.setPattern(QStringLiteral("(\\w+) (\\w+)"));
        bar.setReplacement(QStringLiteral("$2 $1"));
        QCOMPARE(bar.replaceAll(), 2);
        QCOMPARE(e.text(), QStringLiteral("deux 1 trois un un"));

        e.setReadOnly(true);
        QCOMPARE(bar.replaceAll(), 0);
        QVERIFY(!bar.replaceNext());
    }

    void toutSelectionner()
    {
        EditorTab e;
        e.setText(QStringLiteral("x = 1; y = 2; x = 3;"));
        FindBar bar;
        bar.setEditor(&e);
        bar.setPattern(QStringLiteral("x"));
        QCOMPARE(bar.selectAllMatches(), 2);
        QCOMPARE(MultiCursor::ranges(&e).size(), 2);
        QTest::keyClicks(&e, QStringLiteral("z"));
        QCOMPARE(e.text(), QStringLiteral("z = 1; y = 2; z = 3;"));
        bar.setPattern(QStringLiteral("absent"));
        QCOMPARE(bar.selectAllMatches(), 0);
    }

    void touchesDesChamps()
    {
        EditorTab e;
        e.setText(QStringLiteral("a a a"));
        FindBar bar;
        bar.setEditor(&e);
        bar.showFind();
        bar.setPattern(QStringLiteral("a"));
        select(e, 0, 0);
        QTest::keyClick(bar.findField(), Qt::Key_Return);
        QCOMPARE(selection(e), (Match{0, 1}));
        QTest::keyClick(bar.findField(), Qt::Key_Enter, Qt::KeypadModifier);
        QCOMPARE(selection(e), (Match{2, 3}));
        QTest::keyClick(bar.findField(), Qt::Key_Return, Qt::ShiftModifier);
        QCOMPARE(selection(e), (Match{0, 1}));
        bar.setReplacement(QStringLiteral("b"));
        QTest::keyClick(bar.replaceField(), Qt::Key_Return);   // remplace la sélection
        QCOMPARE(e.text(), QStringLiteral("b a a"));
        QCOMPARE(selection(e), (Match{2, 3}));
        QTest::keyClick(bar.findField(), Qt::Key_Return, Qt::AltModifier);
        QCOMPARE(MultiCursor::ranges(&e).size(), 2);
        QTest::keyClick(bar.replaceField(), Qt::Key_Return, Qt::ControlModifier);
        QCOMPARE(e.text(), QStringLiteral("b b b"));
    }

    // Vraies frappes dans la fenêtre : raccourcis de la keymap, échap en deux temps.
    void frappesDansLaFenetre()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        EditorTab *e = window.editorTabs()->newFile();
        e->setText(QStringLiteral("foo bar foo\nfoo"));
        window.show();
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window))
            QSKIP("fenêtre non activable sur cette plateforme");
        FindBar *bar = window.findBar();
        QCOMPARE(bar->editor(), e);
        e->setFocus();
        select(*e, 0, 3);

        QTest::keyClick(e, Qt::Key_F, Qt::ControlModifier);
        QVERIFY(bar->isVisible());
        QCOMPARE(bar->findField()->text(), QStringLiteral("foo"));
        QVERIFY(bar->findField()->hasFocus());
        QTest::keyClick(bar->findField(), Qt::Key_F3);
        QCOMPARE(selection(*e), (Match{8, 11}));
        QTest::keyClick(bar->findField(), Qt::Key_F3, Qt::ShiftModifier);
        QCOMPARE(selection(*e), (Match{0, 3}));
        QTest::keyClick(bar->findField(), Qt::Key_C, Qt::ControlModifier | Qt::AltModifier);
        QVERIFY(bar->options().caseSensitive);
        QTest::keyClick(bar->findField(), Qt::Key_Return, Qt::AltModifier);
        QCOMPARE(MultiCursor::ranges(e).size(), 3);

        // Premier échap : la barre se ferme (les sélections restent), le second les réduit.
        QTest::keyClick(e, Qt::Key_Escape);
        QVERIFY(bar->isHidden());
        QCOMPARE(MultiCursor::ranges(e).size(), 3);
        QTest::keyClick(e, Qt::Key_Escape);
        QCOMPARE(MultiCursor::ranges(e).size(), 1);

        // Échap depuis le champ : ferme la barre et rend la main à l'éditeur.
        QTest::keyClick(e, Qt::Key_H, Qt::ControlModifier);
        QVERIFY(bar->replaceField()->hasFocus());
        QTest::keyClick(bar->replaceField(), Qt::Key_Escape);
        QVERIFY(bar->isHidden());
        QVERIFY(e->hasFocus());

        // F3 et ctrl-f3 depuis l'éditeur, barre fermée.
        select(*e, 12, 12);
        QTest::keyClick(e, Qt::Key_F3, Qt::ControlModifier);
        QCOMPARE(selection(*e), (Match{0, 3}));
        QTest::keyClick(e, Qt::Key_F3);
        QCOMPARE(selection(*e), (Match{8, 11}));
        QVERIFY(bar->isHidden());
    }
};

QTEST_MAIN(TestFindBar)
#include "tst_findbar.moc"
