// Tests de LineOps : commentaires, suppression, déplacement, duplication, jonction et
// sélection de lignes, avec une ou plusieurs sélections, en une seule annulation.

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/LineOps.h"
#include "editor/MultiCursor.h"

#include <QTemporaryDir>
#include <QTest>

using Range = MultiCursor::Range;

namespace {

const LineOps::CommentSyntax hash{QStringLiteral("#"), {}, {}};
const LineOps::CommentSyntax cpp{QStringLiteral("//"), QStringLiteral("/*"), QStringLiteral("*/")};
const LineOps::CommentSyntax html{{}, QStringLiteral("<!--"), QStringLiteral("-->")};

void setCarets(QsciScintilla &e, const QList<long> &positions)
{
    QList<Range> list;
    for (long p : positions)
        list << Range{p, p};
    MultiCursor::setRanges(&e, list, 0);
}

QList<long> caretPositions(const QsciScintilla &e)
{
    QList<long> list;
    for (const Range &r : MultiCursor::ranges(&e))
        list << r.caret;
    std::sort(list.begin(), list.end());
    return list;
}

} // namespace

class TestLineOps : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void commenterAuNiveauLeMoinsIndente()
    {
        EditorTab e;
        e.setText(QStringLiteral("def f():\n    a = 1\n\n    b = 2\nx"));
        // Sélection de « a = 1 » à « b = 2 » (la ligne vide est gardée telle quelle).
        MultiCursor::setRanges(&e, {Range{13, 30}}, 0);
        QVERIFY(LineOps::toggleComments(&e, hash));
        QCOMPARE(e.text(), QStringLiteral("def f():\n    # a = 1\n\n    # b = 2\nx"));
        QCOMPARE(MultiCursor::ranges(&e).first(), (Range{15, 34}));   // la sélection suit
        QVERIFY(LineOps::toggleComments(&e, hash));
        QCOMPARE(e.text(), QStringLiteral("def f():\n    a = 1\n\n    b = 2\nx"));
        QCOMPARE(MultiCursor::ranges(&e).first(), (Range{13, 30}));
    }

    void commenterMelange()
    {
        EditorTab e;
        e.setText(QStringLiteral("// a\nb\n  c"));
        e.selectAll();
        LineOps::toggleComments(&e, cpp);   // pas toutes commentées : on commente tout
        QCOMPARE(e.text(), QStringLiteral("// // a\n// b\n//   c"));
        e.undo();   // une seule annulation
        QCOMPARE(e.text(), QStringLiteral("// a\nb\n  c"));
        setCarets(e, {1});
        LineOps::toggleComments(&e, cpp);   // décommente, même sans espace après //
        QCOMPARE(e.text(), QStringLiteral("a\nb\n  c"));
        QCOMPARE(caretPositions(e), (QList<long>{0}));
    }

    void commenterPlusieursCurseursEtFinDeSelection()
    {
        EditorTab e;
        e.setText(QStringLiteral("a\nb\nc\nd"));
        // Sélection de « a » jusqu'au début de « c » : c n'est pas pris ; curseur sur d.
        MultiCursor::setRanges(&e, {Range{0, 4}, Range{7, 7}}, 0);
        LineOps::toggleComments(&e, hash);
        QCOMPARE(e.text(), QStringLiteral("# a\n# b\nc\n# d"));
        QCOMPARE(caretPositions(e), (QList<long>{8, 13}));
    }

    void commenterAvecAccents()
    {
        EditorTab e;
        e.setText(QStringLiteral("été = 1"));
        setCarets(e, {5});   // après « été » (5 octets)
        LineOps::toggleComments(&e, hash);
        QCOMPARE(e.text(), QStringLiteral("# été = 1"));
        QCOMPARE(caretPositions(e), (QList<long>{7}));
    }

    void commentaireDeBloc()
    {
        EditorTab e;
        e.setText(QStringLiteral("  <p>\n  </p>"));
        e.selectAll();
        LineOps::toggleComments(&e, html);
        QCOMPARE(e.text(), QStringLiteral("  <!-- <p>\n  </p> -->"));
        LineOps::toggleComments(&e, html);
        QCOMPARE(e.text(), QStringLiteral("  <p>\n  </p>"));
        // Une seule ligne.
        e.setText(QStringLiteral("x"));
        LineOps::toggleComments(&e, html);
        QCOMPARE(e.text(), QStringLiteral("<!-- x -->"));
        LineOps::toggleComments(&e, html);
        QCOMPARE(e.text(), QStringLiteral("x"));
    }

    void sansSyntaxe()
    {
        EditorTab e;
        e.setText(QStringLiteral("texte"));
        QVERIFY(!LineOps::toggleComments(&e, {}));
        QCOMPARE(e.text(), QStringLiteral("texte"));
    }

    void commandeSelonLeLangage()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("a.py"));
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        window.openFile(path);
        EditorTab *e = window.editorTabs()->currentEditor();
        e->setText(QStringLiteral("x = 1"));
        QVERIFY(window.commands()->run(QStringLiteral("editor:toggle-line-comments")));
        QCOMPARE(e->text(), QStringLiteral("# x = 1"));
    }

    void reindenterLeFichier()
    {
        EditorTab e;
        e.forceLanguage(QStringLiteral("cpp"));
        const QString source = QStringLiteral("void f()\r\n{\r\na(\"é\");\r\n\r\n      b();\r\n}");
        e.setText(source);
        e.setModified(false);
        setCarets(e, {14, 34});   // après « a( » et au début de « b »
        QCOMPARE(LineOps::reindent(&e, e.language()), Reindenter::Status::Done);
        const QString done = QStringLiteral("void f()\r\n{\r\n    a(\"é\");\r\n\r\n    b();\r\n}");
        QCOMPARE(e.text(), done);
        QCOMPARE(caretPositions(e).first(), 18);   // les curseurs suivent leur texte
        e.undo();
        QCOMPARE(e.text(), source);   // une seule annulation
        QVERIFY(!e.isModified());
    }

    void reindenterDejaPropre()
    {
        EditorTab e;
        e.forceLanguage(QStringLiteral("cpp"));
        e.setText(QStringLiteral("{\n    a();\n}\n"));
        e.setModified(false);
        QCOMPARE(LineOps::reindent(&e, e.language()), Reindenter::Status::Done);
        QVERIFY(!e.isModified());
    }

    void reindenterLaSelection()
    {
        EditorTab e;
        e.forceLanguage(QStringLiteral("cpp"));
        // Bloc à 2 espaces : la sélection se cale sur la ligne d'avant.
        e.setText(QStringLiteral("{\n  if (a) {\nb();\nc();\n}\nd();\n}\n"));
        MultiCursor::setRanges(&e, {Range{13, 22}}, 0);
        QCOMPARE(LineOps::reindent(&e, e.language()), Reindenter::Status::Done);
        QCOMPARE(e.text(), QStringLiteral("{\n  if (a) {\n      b();\n      c();\n}\nd();\n}\n"));
    }

    void reindenterPythonPartiel()
    {
        EditorTab e;
        e.forceLanguage(QStringLiteral("python"));
        const QString source = QStringLiteral("if a:\n  b\n  c\n");
        e.setText(source);
        MultiCursor::setRanges(&e, {Range{6, 9}}, 0);   // « b » seul : la structure changerait
        QCOMPARE(LineOps::reindent(&e, e.language()), Reindenter::Status::Ambiguous);
        QCOMPARE(e.text(), source);
    }

    void reindenterAvecTabulations()
    {
        EditorTab e;
        e.forceLanguage(QStringLiteral("cpp"));
        e.setIndentationsUseTabs(true);
        e.setText(QStringLiteral("{\n    {\n        a();\n    }\n}\n"));
        QCOMPARE(LineOps::reindent(&e, e.language()), Reindenter::Status::Done);
        QCOMPARE(e.text(), QStringLiteral("{\n\t{\n\t\ta();\n\t}\n}\n"));
    }

    void commandeReindenter()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        window.openFile(tmp.filePath(QStringLiteral("a.json")));
        EditorTab *e = window.editorTabs()->currentEditor();
        e->setText(QStringLiteral("{\n\"a\": 1\n}"));
        QVERIFY(window.commands()->run(QStringLiteral("editor:auto-indent")));
        QCOMPARE(e->text(), QStringLiteral("{\n    \"a\": 1\n}"));
    }

    void supprimerDesLignes()
    {
        EditorTab e;
        e.setText(QStringLiteral("un\ndeux\ntrois\nquatre"));
        setCarets(e, {5});   // « deux », colonne 2
        LineOps::deleteLines(&e);
        QCOMPARE(e.text(), QStringLiteral("un\ntrois\nquatre"));
        QCOMPARE(caretPositions(e), (QList<long>{5}));   // même colonne sur « trois »
        // Dernière ligne : la fin de ligne d'avant part aussi.
        setCarets(e, {e.text().size()});
        LineOps::deleteLines(&e);
        QCOMPARE(e.text(), QStringLiteral("un\ntrois"));
        // Deux curseurs.
        e.setText(QStringLiteral("a\nb\nc\nd\ne"));
        setCarets(e, {0, 4});
        LineOps::deleteLines(&e);
        QCOMPARE(e.text(), QStringLiteral("b\nd\ne"));
        QCOMPARE(caretPositions(e), (QList<long>{0, 2}));
        e.undo();
        QCOMPARE(e.text(), QStringLiteral("a\nb\nc\nd\ne"));
    }

    void deplacerDesLignes()
    {
        EditorTab e;
        e.setText(QStringLiteral("a\nb\nc\nd"));
        setCarets(e, {2});   // sur « b »
        QVERIFY(LineOps::moveLines(&e, -1));
        QCOMPARE(e.text(), QStringLiteral("b\na\nc\nd"));
        QCOMPARE(caretPositions(e), (QList<long>{0}));
        QVERIFY(!LineOps::moveLines(&e, -1));   // déjà en haut
        QCOMPARE(e.text(), QStringLiteral("b\na\nc\nd"));

        // Un bloc sélectionné descend jusqu'en bas, sélection comprise.
        MultiCursor::setRanges(&e, {Range{0, 3}}, 0);   // « b » et « a » (de b au milieu de a)
        QVERIFY(LineOps::moveLines(&e, 1));
        QCOMPARE(e.text(), QStringLiteral("c\nb\na\nd"));
        QCOMPARE(MultiCursor::ranges(&e).first(), (Range{2, 5}));
        QVERIFY(LineOps::moveLines(&e, 1));
        QCOMPARE(e.text(), QStringLiteral("c\nd\nb\na"));   // la dernière ligne sans fin de ligne
        QVERIFY(!LineOps::moveLines(&e, 1));
        e.undo();
        QCOMPARE(e.text(), QStringLiteral("c\nb\na\nd"));
    }

    void deplacerPlusieursCurseurs()
    {
        EditorTab e;
        e.setText(QStringLiteral("1\n2\n3\n4\n5"));
        setCarets(e, {3, 7});   // lignes 2 et 4
        QVERIFY(LineOps::moveLines(&e, -1));
        QCOMPARE(e.text(), QStringLiteral("2\n1\n4\n3\n5"));
        QCOMPARE(caretPositions(e), (QList<long>{1, 5}));
    }

    void deplacerAvecFinsDeLigneWindows()
    {
        EditorTab e;
        e.setEolMode(QsciScintilla::EolWindows);
        e.setText(QStringLiteral("a\r\nb\r\nc"));
        setCarets(e, {e.text().size()});   // sur « c »
        QVERIFY(LineOps::moveLines(&e, -1));
        QCOMPARE(e.text(), QStringLiteral("a\r\nc\r\nb"));
    }

    void dupliquer()
    {
        EditorTab e;
        e.setText(QStringLiteral("a\nbc\nx\nd"));
        setCarets(e, {3, 8});   // « bc » colonne 1, fin de « d »
        LineOps::duplicateLines(&e);
        QCOMPARE(e.text(), QStringLiteral("a\nbc\nbc\nx\nd\nd"));
        QCOMPARE(caretPositions(e), (QList<long>{6, 13}));   // sur les copies
        e.undo();
        QCOMPARE(e.text(), QStringLiteral("a\nbc\nx\nd"));
        // Deux lignes voisines forment un seul bloc, copié d'un coup.
        setCarets(e, {0, 2});
        LineOps::duplicateLines(&e);
        QCOMPARE(e.text(), QStringLiteral("a\nbc\na\nbc\nx\nd"));
    }

    void joindre()
    {
        EditorTab e;
        e.setText(QStringLiteral("a  \n    b\nc\n\nd"));
        setCarets(e, {0});
        LineOps::joinLines(&e);
        QCOMPARE(e.text(), QStringLiteral("a b\nc\n\nd"));
        QCOMPARE(caretPositions(e), (QList<long>{1}));
        // Sélection sur plusieurs lignes, ligne vide comprise.
        MultiCursor::setRanges(&e, {Range{4, 8}}, 0);
        LineOps::joinLines(&e);
        QCOMPARE(e.text(), QStringLiteral("a b\nc d"));
        // Dernière ligne : rien.
        setCarets(e, {6});
        LineOps::joinLines(&e);
        QCOMPARE(e.text(), QStringLiteral("a b\nc d"));
    }

    void selectionnerDesLignes()
    {
        EditorTab e;
        e.setText(QStringLiteral("a\nb\nc"));
        setCarets(e, {2});
        LineOps::selectLines(&e);
        QCOMPARE(MultiCursor::ranges(&e).first(), (Range{2, 4}));
        LineOps::selectLines(&e);   // répété : descend
        QCOMPARE(MultiCursor::ranges(&e).first(), (Range{2, 5}));
    }
};

QTEST_MAIN(TestLineOps)
#include "tst_lineops.moc"
