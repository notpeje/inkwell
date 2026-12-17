// Tests d'Autocomplete : mots des documents, candidats (snippets en tête, score flou),
// liste ouverte pendant la frappe, choix d'un mot ou d'un snippet, réglages, échap.

#include "app/MainWindow.h"
#include "config/Config.h"
#include "editor/Autocomplete.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/MultiCursor.h"
#include "editor/SnippetLibrary.h"
#include "editor/SnippetSession.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

namespace {

QStringList texts(const QList<Autocomplete::Candidate> &list)
{
    QStringList out;
    for (const Autocomplete::Candidate &c : list)
        out << c.text;
    return out;
}

EditorSettings withMinLength(int n, bool enabled = true)
{
    EditorSettings s;
    s.autocomplete = enabled;
    s.autocompleteMinLength = n;
    return s;
}

} // namespace

class TestAutocomplete : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void motsDUnTexte()
    {
        const QStringList words = Autocomplete::extractWords(
            QStringLiteral("foo_bar = fooBar(42, ab, été) + foo_bar + x123 + 123abc"));
        QCOMPARE(words, (QStringList{QStringLiteral("foo_bar"), QStringLiteral("fooBar"), QStringLiteral("été"),
                                     QStringLiteral("x123")}));
        QCOMPARE(Autocomplete::extractWords(QStringLiteral("aaa bbb ccc ddd"), 2).size(), 2);   // plafond
    }

    void motsRelusSeulementApresModification()
    {
        EditorTab e;
        e.setText(QStringLiteral("alpha beta"));
        QCOMPARE(e.autocomplete()->words(), (QStringList{QStringLiteral("alpha"), QStringLiteral("beta")}));
        e.append(QStringLiteral(" gamma"));
        QVERIFY(e.autocomplete()->words().contains(QStringLiteral("gamma")));
    }

    void grosDocumentDebutSeulement()
    {
        // Accents : deux octets, la coupure peut tomber au milieu d'un caractère.
        const QString filler = QStringLiteral("x") + QString(Autocomplete::MaxScannedChars / 2, QChar(0xE9)) + QLatin1Char('\n');
        EditorTab e;
        e.setText(QStringLiteral("premier\n") + filler + QStringLiteral("dernier\n"));
        QVERIFY(e.autocomplete()->words().contains(QStringLiteral("premier")));
        QVERIFY(!e.autocomplete()->words().contains(QStringLiteral("dernier")));
    }

    void prefixeSurUneLigneEnorme()
    {
        EditorTab e;
        e.setText(QString(50000, QChar(0xE9)) + QStringLiteral(" été_2"));
        e.setCursorPosition(0, 50006);
        QCOMPARE(e.autocomplete()->prefixAtCaret(), QStringLiteral("été_2"));
        for (int column : {40000, 40001}) {   // mot démesuré : aucun préfixe plutôt qu'un morceau
            e.setCursorPosition(0, column);
            QCOMPARE(e.autocomplete()->prefixAtCaret(), QString());
        }
    }

    void candidatsTries()
    {
        EditorTab e;
        SnippetLibrary lib;
        e.forceLanguage(QStringLiteral("python"));
        e.setSnippetLibrary(&lib);
        e.setText(QStringLiteral("whale = 1\nwhile_loop = 2\nnowhile = 3\nwhi"));
        const QStringList list = texts(e.autocomplete()->candidates(QStringLiteral("whi")));
        // Snippet « while » d'abord, puis les mots ; « nowhile » écarté (première lettre),
        // le mot en cours de frappe aussi.
        QCOMPARE(list.first(), QStringLiteral("while"));
        QVERIFY(list.contains(QStringLiteral("while_loop")));
        QVERIFY(!list.contains(QStringLiteral("nowhile")));
        QVERIFY(!list.contains(QStringLiteral("whi")));
        QVERIFY(!list.contains(QStringLiteral("whale")));   // pas de « i »
        QVERIFY(e.autocomplete()->candidates(QStringLiteral("whi")).first().isSnippet);
        // Sans casse.
        QVERIFY(texts(e.autocomplete()->candidates(QStringLiteral("WHILE_L"))).contains(QStringLiteral("while_loop")));
    }

    void motsDesAutresOnglets()
    {
        EditorTabs tabs;
        EditorTab *a = tabs.newFile();
        EditorTab *b = tabs.newFile();
        a->setText(QStringLiteral("parametre_global"));
        b->setText(QStringLiteral("par"));
        QVERIFY(texts(b->autocomplete()->candidates(QStringLiteral("par"))).contains(QStringLiteral("parametre_global")));
    }

    void listePendantLaFrappe()
    {
        EditorTab e;
        e.applySettings(withMinLength(3), Theme::dark());
        e.setText(QStringLiteral("variable_longue\n"));
        e.setCursorPosition(1, 0);
        QTest::keyClicks(&e, QStringLiteral("va"));
        QVERIFY(!e.isListActive());   // 2 lettres : pas encore
        QTest::keyClicks(&e, QStringLiteral("r"));
        QVERIFY(e.isListActive());
        QTest::keyClick(&e, Qt::Key_Backspace);   // la liste suit, même sous le minimum
        QVERIFY(e.isListActive());
        QTest::keyClicks(&e, QStringLiteral("r"));
        QTest::keyClick(&e, Qt::Key_Return);      // Entrée : choix, pas de saut de ligne
        QCOMPARE(e.text(), QStringLiteral("variable_longue\nvariable_longue"));
        QVERIFY(!e.isListActive());
        QTest::keyClicks(&e, QStringLiteral(" "));   // espace : rien
        QVERIFY(!e.isListActive());
    }

    // QScintilla plante si la liste s'ouvre alors que le curseur est hors de tout écran.
    void pasDeListeHorsDeLEcran()
    {
        EditorTab e;
        e.setText(QStringLiteral("variable_longue\n"));
        e.resize(600, 300);
        e.show();
        e.move(-400, 20);
        QTRY_VERIFY(e.mapToGlobal(QPoint(0, 0)).x() < -300);
        e.setCursorPosition(1, 0);
        QTest::keyClicks(&e, QStringLiteral("var"));
        QVERIFY(!e.isListActive());
        e.autocomplete()->activate();
        QVERIFY(!e.isListActive());
        QCOMPARE(e.text(), QStringLiteral("variable_longue\nvar"));
        e.move(20, 20);   // revenue à l'écran : la liste aussi
        QTRY_VERIFY(e.mapToGlobal(QPoint(0, 0)).x() >= 0);
        e.autocomplete()->activate();
        QVERIFY(e.isListActive());
    }

    void espaceFermeLaListe()
    {
        EditorTab e;
        e.setText(QStringLiteral("variable_longue\n"));
        e.setCursorPosition(1, 0);
        QTest::keyClicks(&e, QStringLiteral("var"));
        QVERIFY(e.isListActive());
        QTest::keyClicks(&e, QStringLiteral(" "));
        QVERIFY(!e.isListActive());
        QCOMPARE(e.text(), QStringLiteral("variable_longue\nvar "));
    }

    void choixDUnSnippetParTab()
    {
        EditorTab e;
        SnippetLibrary lib;
        e.forceLanguage(QStringLiteral("python"));
        e.setSnippetLibrary(&lib);
        QTest::keyClicks(&e, QStringLiteral("ifm"));   // « ifmain »
        QVERIFY(e.isListActive());
        QTest::keyClick(&e, Qt::Key_Tab);
        QCOMPARE(e.text(), QStringLiteral("if __name__ == \"__main__\":\n    main()"));
        QVERIFY(e.snippetSession()->isActive());
        const MultiCursor::Range r = MultiCursor::ranges(&e).first();
        QCOMPARE(e.text(static_cast<int>(r.start()), static_cast<int>(r.end())), QStringLiteral("main()"));
    }

    void prefixeCourtDeSnippet()
    {
        // « if » : 2 lettres, sous le minimum (3), mais préfixe exact d'un snippet python.
        EditorTab e;
        SnippetLibrary lib;
        e.forceLanguage(QStringLiteral("python"));
        e.setSnippetLibrary(&lib);
        e.applySettings(withMinLength(3), Theme::dark());
        QTest::keyClicks(&e, QStringLiteral("i"));
        QVERIFY(!e.isListActive());
        QTest::keyClicks(&e, QStringLiteral("f"));
        QVERIFY(e.isListActive());
        const QStringList shown = texts(e.autocomplete()->candidates(QStringLiteral("if")));
        QVERIFY(shown.contains(QStringLiteral("if")));
        QVERIFY(shown.contains(QStringLiteral("ifmain")));
        // Pas de snippet « va » : la longueur minimale reste la règle.
        EditorTab f;
        f.forceLanguage(QStringLiteral("python"));
        f.setSnippetLibrary(&lib);
        f.applySettings(withMinLength(3), Theme::dark());
        QTest::keyClicks(&f, QStringLiteral("va"));
        QVERIFY(!f.isListActive());
    }

    // « if » puis flèche bas, une seule fois : le deuxième choix (« ifmain »).
    void flecheBasChoisitLeDeuxieme()
    {
        EditorTab e;
        SnippetLibrary lib;
        e.forceLanguage(QStringLiteral("python"));
        e.setSnippetLibrary(&lib);
        e.applySettings(withMinLength(3), Theme::dark());
        e.resize(600, 400);
        e.show();
        QTest::keyClicks(&e, QStringLiteral("if"));
        QVERIFY(e.isListActive());
        // Le premier choix est sélectionné d'emblée.
        QCOMPARE(e.SendScintilla(QsciScintillaBase::SCI_AUTOCGETCURRENT), 0L);
        QTest::keyClick(&e, Qt::Key_Down);
        QVERIFY(e.isListActive());
        QCOMPARE(e.SendScintilla(QsciScintillaBase::SCI_AUTOCGETCURRENT), 1L);
        QTest::keyClick(&e, Qt::Key_Return);
        QCOMPARE(e.text(), QStringLiteral("if __name__ == \"__main__\":\n    main()"));
    }

    void reglages()
    {
        EditorTab e;
        e.applySettings(withMinLength(3, false), Theme::dark());
        e.setText(QStringLiteral("variable_longue\n"));
        e.setCursorPosition(1, 0);
        QTest::keyClicks(&e, QStringLiteral("var"));
        QVERIFY(!e.isListActive());   // désactivée
        e.autocomplete()->activate();   // ctrl-space : quand même
        QVERIFY(e.isListActive());
        e.cancelList();

        EditorTab f;
        f.applySettings(withMinLength(1), Theme::dark());
        f.setText(QStringLiteral("variable_longue\n"));
        f.setCursorPosition(1, 0);
        QTest::keyClicks(&f, QStringLiteral("v"));
        QVERIFY(f.isListActive());
    }

    void plusieursCurseursPasDeListe()
    {
        EditorTab e;
        e.setText(QStringLiteral("variable_longue\n\n"));
        MultiCursor::setRanges(&e, {MultiCursor::Range{16, 16}, MultiCursor::Range{17, 17}}, 0);
        QTest::keyClicks(&e, QStringLiteral("var"));
        QVERIFY(!e.isListActive());
    }

    void listeDesSnippets()
    {
        EditorTab e;
        SnippetLibrary lib;
        e.forceLanguage(QStringLiteral("bash"));
        e.setSnippetLibrary(&lib);
        e.setText(QStringLiteral("x "));
        e.setCursorPosition(0, 2);
        e.autocomplete()->showSnippets();
        QVERIFY(e.isListActive());
        // Le premier par ordre de préfixe : « alias ».
        QTest::keyClick(&e, Qt::Key_Return);
        QCOMPARE(e.text(), QStringLiteral("x alias name=\"#statement\""));
    }

    // Dans la fenêtre : échap ferme la liste sans réduire les sélections ; ctrl-space l'ouvre.
    void dansLaFenetre()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        EditorTab *e = window.editorTabs()->newFile();
        e->setText(QStringLiteral("variable_longue\n"));
        window.show();
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window))
            QSKIP("fenêtre non activable sur cette plateforme");
        e->setFocus();
        e->setCursorPosition(1, 0);
        QTest::keyClicks(e, QStringLiteral("var"));
        QVERIFY(e->isListActive());
        QTest::keyClick(e, Qt::Key_Escape);
        QVERIFY(!e->isListActive());
        QCOMPARE(e->text(), QStringLiteral("variable_longue\nvar"));
        QTest::keyClick(e, Qt::Key_Space, Qt::ControlModifier);
        QVERIFY(e->isListActive());
        QTest::keyClick(e, Qt::Key_Tab);
        QCOMPARE(e->text(), QStringLiteral("variable_longue\nvariable_longue"));
    }

    // Les séquences (« alt-g down ») ne privent pas l'éditeur des flèches seules.
    void flechesDansLaFenetre()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        EditorTab *e = window.editorTabs()->newFile();
        e->forceLanguage(QStringLiteral("python"));
        window.show();
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window))
            QSKIP("fenêtre non activable sur cette plateforme");
        e->setFocus();
        QTest::keyClicks(e, QStringLiteral("if"));
        QVERIFY(e->isListActive());
        QTest::keyClick(e, Qt::Key_Down);
        QTest::keyClick(e, Qt::Key_Return);
        QCOMPARE(e->text(), QStringLiteral("if __name__ == \"__main__\":\n    main()"));

        // Sans liste : le curseur change de ligne.
        e->setText(QStringLiteral("a\nb\nc"));
        e->setCursorPosition(0, 0);
        int line = -1;
        int index = -1;
        QTest::keyClick(e, Qt::Key_Down);
        QTest::keyClick(e, Qt::Key_Down);
        QTest::keyClick(e, Qt::Key_Up);
        e->getCursorPosition(&line, &index);
        QCOMPARE(line, 1);

        // La séquence, elle, va au raccourci : le curseur ne bouge pas.
        QTest::keyClick(e, Qt::Key_G, Qt::AltModifier);
        QTest::keyClick(e, Qt::Key_Down);
        e->getCursorPosition(&line, &index);
        QCOMPARE(line, 1);
        QCOMPARE(e->text(), QStringLiteral("a\nb\nc"));
        // Séquence finie : la flèche revient à l'éditeur.
        QTest::keyClick(e, Qt::Key_Down);
        e->getCursorPosition(&line, &index);
        QCOMPARE(line, 2);
    }

    // snippets.json enregistré dans Inkwell : relu aussitôt.
    void fichierPersoRelu()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        const QString path = window.snippets()->userPath();
        QCOMPARE(path, tmp.filePath(QStringLiteral("snippets.json")));
        QVERIFY(window.snippets()->ensureUserFile());
        window.openFile(path);
        EditorTab *e = window.editorTabs()->currentEditor();
        e->setText(QStringLiteral(R"({"*": {"S": {"prefix": "sigx", "body": "-- moi"}}})"));
        QVERIFY(window.editorTabs()->save(e));
        bool found = false;
        for (const auto &s : window.snippets()->snippets(QStringLiteral("yaml")))
            found = found || s.prefix == QLatin1String("sigx");
        QVERIFY(found);
    }
};

QTEST_MAIN(TestAutocomplete)
#include "tst_autocomplete.moc"
