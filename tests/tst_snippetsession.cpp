// Tests de SnippetSession, par de vraies frappes dans l'éditeur : préfixe + Tab, champs
// parcourus avec Tab / shift-Tab, miroirs, indentation, échap, annulation en une fois.

#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/MultiCursor.h"
#include "editor/SnippetLibrary.h"
#include "editor/SnippetSession.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

namespace {

QStringList selectedTexts(const QsciScintilla &e)
{
    QList<MultiCursor::Range> list = MultiCursor::ranges(&e);
    std::sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.start() < b.start(); });
    QStringList texts;
    for (const MultiCursor::Range &r : list)
        texts << e.text(static_cast<int>(r.start()), static_cast<int>(r.end()));
    return texts;
}

long caret(const QsciScintilla &e)
{
    return e.SendScintilla(QsciScintillaBase::SCI_GETCURRENTPOS);
}

// Snippets perso de test (python), chargés dans une bibliothèque.
class Fixture
{
public:
    Fixture()
    {
        QFile f(m_dir.filePath(QStringLiteral("snippets.json")));
        if (f.open(QIODevice::WriteOnly))
            f.write(R"({"python": {
                "Affectation": {"prefix": "aff", "body": "${1:a} = $1;"},
                "Appel": {"prefix": "call", "body": "f(${1:a}${2:, ${3:b}})$0"},
                "Bloc": {"prefix": "blk", "body": "if ${1:x}:\n\t${2:pass}\nfin"},
                "Sans champ": {"prefix": "plain", "body": "bonjour"},
                "Fin": {"prefix": "fin0", "body": "(${1:a})$0;"}
            }})");
        f.close();
        library = std::make_unique<SnippetLibrary>(f.fileName());
        library->loadUser();
        editor.forceLanguage(QStringLiteral("python"));
        editor.setSnippetLibrary(library.get());
    }

    void type(const QString &text, Qt::Key key = Qt::Key_Tab) {
        QTest::keyClicks(&editor, text);
        QTest::keyClick(&editor, key);
    }

    QTemporaryDir m_dir;
    std::unique_ptr<SnippetLibrary> library;
    EditorTab editor;
};

} // namespace

class TestSnippetSession : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void classePythonFournie()
    {
        EditorTab e;
        SnippetLibrary lib;
        e.forceLanguage(QStringLiteral("python"));
        e.setSnippetLibrary(&lib);
        QTest::keyClicks(&e, QStringLiteral("class"));
        QTest::keyClick(&e, Qt::Key_Tab);
        QVERIFY(e.text().startsWith(QStringLiteral("class ClassName:\n    \"\"\"Docstring for ClassName.\"\"\"")));
        // $1 et son miroir dans la docstring, sélectionnés ensemble.
        QCOMPARE(selectedTexts(e), (QStringList{QStringLiteral("ClassName"), QStringLiteral("ClassName")}));
        QTest::keyClicks(&e, QStringLiteral("Chat"));
        QVERIFY(e.text().startsWith(QStringLiteral("class Chat:\n    \"\"\"Docstring for Chat.\"\"\"")));
        QTest::keyClick(&e, Qt::Key_Tab);
        QCOMPARE(selectedTexts(e), QStringList{QStringLiteral("Docstring for Chat.")});
        QTest::keyClick(&e, Qt::Key_Tab);
        QCOMPARE(selectedTexts(e), (QStringList{QStringLiteral("arg"), QStringLiteral("arg"), QStringLiteral("arg")}));
        QTest::keyClicks(&e, QStringLiteral("nom"));
        QVERIFY(e.text().contains(QStringLiteral("def __init__(self, nom):")));
        QVERIFY(e.text().contains(QStringLiteral("self.nom = nom")));
        QTest::keyClick(&e, Qt::Key_Tab);
        QCOMPARE(selectedTexts(e), QStringList{QStringLiteral("Initialize the instance.")});
        QTest::keyClick(&e, Qt::Key_Tab);   // $0 : fin de la session
        QVERIFY(!e.snippetSession()->isActive());
        QVERIFY(!e.text().contains(QStringLiteral("super()")));
    }

    // Fonction : docstring (PEP 257), puis le curseur dans le corps.
    void fonctionPythonDocumentee()
    {
        EditorTab e;
        SnippetLibrary lib;
        e.forceLanguage(QStringLiteral("python"));
        e.setSnippetLibrary(&lib);
        QTest::keyClicks(&e, QStringLiteral("def"));
        for (int i = 0; i < 4; ++i)
            QTest::keyClick(&e, Qt::Key_Tab);
        QVERIFY(!e.snippetSession()->isActive());
        QCOMPARE(e.text(), QStringLiteral("def function_name(arg):\n    \"\"\"Do something.\"\"\"\n    "));
        QCOMPARE(caret(e), static_cast<long>(e.text().size()));
    }

    // « classh » : variante avec classe parente, à remplacer (deuxième champ).
    void classePythonAvecParent()
    {
        EditorTab e;
        SnippetLibrary lib;
        e.forceLanguage(QStringLiteral("python"));
        e.setSnippetLibrary(&lib);
        QTest::keyClicks(&e, QStringLiteral("classh"));
        QTest::keyClick(&e, Qt::Key_Tab);
        QTest::keyClicks(&e, QStringLiteral("Chat"));
        QTest::keyClick(&e, Qt::Key_Tab);
        QCOMPARE(selectedTexts(e), QStringList{QStringLiteral("Parent")});
        QTest::keyClicks(&e, QStringLiteral("Animal"));
        QVERIFY(e.text().startsWith(QStringLiteral("class Chat(Animal):\n")));
        QVERIFY(e.text().contains(QStringLiteral("super().__init__()")));
    }

    void envDonnePython3()
    {
        EditorTab e;
        SnippetLibrary lib;
        e.forceLanguage(QStringLiteral("python"));
        e.setSnippetLibrary(&lib);
        QTest::keyClicks(&e, QStringLiteral("env"));
        QTest::keyClick(&e, Qt::Key_Tab);
        QCOMPARE(e.text(), QStringLiteral("#!/usr/bin/env python3\n"));
        QCOMPARE(caret(e), 23L);
        QVERIFY(!e.snippetSession()->isActive());
    }

    // Ansible : indentation YAML de 2 espaces écrite dans le snippet, gardée telle quelle,
    // sous la liste de tâches (indentation de la ligne reprise).
    void tacheAnsible()
    {
        EditorTab e;
        SnippetLibrary lib;
        e.forceLanguage(QStringLiteral("ansible"));
        e.setSnippetLibrary(&lib);
        e.setText(QStringLiteral("  tasks:\n    "));
        e.setCursorPosition(1, 4);
        QTest::keyClicks(&e, QStringLiteral("apt"));
        e.cancelList();
        QTest::keyClick(&e, Qt::Key_Tab);
        QCOMPARE(e.text(), QStringLiteral("  tasks:\n"
                                          "    - name: Installer les paquets\n"
                                          "      ansible.builtin.apt:\n"
                                          "        name:\n"
                                          "          - paquet\n"
                                          "        state: present\n"
                                          "        update_cache: true\n"
                                          "      become: true"));
        QCOMPARE(selectedTexts(e), QStringList{QStringLiteral("Installer les paquets")});

        // Handler : le nom du service passe dans « name: » (miroir dans un défaut).
        EditorTab h;
        h.forceLanguage(QStringLiteral("ansible"));
        h.setSnippetLibrary(&lib);
        h.applySettings([] { EditorSettings s; s.autocomplete = false; return s; }(), Theme::dark());
        QTest::keyClicks(&h, QStringLiteral("handler"));
        QTest::keyClick(&h, Qt::Key_Tab);
        QTest::keyClick(&h, Qt::Key_Tab);   // $2 : le service dans le nom
        QTest::keyClicks(&h, QStringLiteral("ssh"));
        QVERIFY(h.text().startsWith(QStringLiteral("- name: Redémarrer ssh\n  ansible.builtin.systemd:\n    name: ssh\n")));
    }

    void miroirsEtUneSeuleAnnulation()
    {
        Fixture f;
        f.type(QStringLiteral("aff"));
        QCOMPARE(f.editor.text(), QStringLiteral("a = a;"));
        QCOMPARE(MultiCursor::ranges(&f.editor).size(), 2);
        QTest::keyClicks(&f.editor, QStringLiteral("xy"));
        QCOMPARE(f.editor.text(), QStringLiteral("xy = xy;"));
        QTest::keyClick(&f.editor, Qt::Key_Tab);   // pas d'autre champ : fin du snippet
        QVERIFY(!f.editor.snippetSession()->isActive());
        QCOMPARE(caret(f.editor), 8L);
        // La frappe s'annule en une ou plusieurs fois (regroupement de Scintilla), puis
        // le déploiement entier d'un coup.
        for (int i = 0; i < 4 && f.editor.text() != QLatin1String("a = a;"); ++i)
            f.editor.undo();
        QCOMPARE(f.editor.text(), QStringLiteral("a = a;"));
        f.editor.undo();
        QCOMPARE(f.editor.text(), QStringLiteral("aff"));
    }

    void champsImbriquesEtRetour()
    {
        Fixture f;
        f.type(QStringLiteral("call"));
        QCOMPARE(f.editor.text(), QStringLiteral("f(a, b)"));
        QCOMPARE(selectedTexts(f.editor), QStringList{QStringLiteral("a")});
        QTest::keyClick(&f.editor, Qt::Key_Tab);
        QCOMPARE(selectedTexts(f.editor), QStringList{QStringLiteral(", b")});
        QTest::keyClick(&f.editor, Qt::Key_Tab);
        QCOMPARE(selectedTexts(f.editor), QStringList{QStringLiteral("b")});
        QTest::keyClick(&f.editor, Qt::Key_Backtab, Qt::ShiftModifier);
        QCOMPARE(selectedTexts(f.editor), QStringList{QStringLiteral(", b")});
        QTest::keyClick(&f.editor, Qt::Key_Backtab, Qt::ShiftModifier);
        QCOMPARE(selectedTexts(f.editor), QStringList{QStringLiteral("a")});
        QTest::keyClick(&f.editor, Qt::Key_Backtab, Qt::ShiftModifier);   // déjà au premier
        QCOMPARE(selectedTexts(f.editor), QStringList{QStringLiteral("a")});
        QTest::keyClick(&f.editor, Qt::Key_Tab);
        QTest::keyClicks(&f.editor, QStringLiteral("z"));   // $3 effacé avec $2 : sauté
        QCOMPARE(f.editor.text(), QStringLiteral("f(az)"));
        QTest::keyClick(&f.editor, Qt::Key_Tab);
        QCOMPARE(caret(f.editor), 5L);   // $0
        QVERIFY(!f.editor.snippetSession()->isActive());
    }

    void champVideALaLimiteDUnAutre()
    {
        Fixture f;
        f.type(QStringLiteral("fin0"));
        QCOMPARE(f.editor.text(), QStringLiteral("(a);"));
        QTest::keyClicks(&f.editor, QStringLiteral("long"));   // $0 reste après « ) »
        QTest::keyClick(&f.editor, Qt::Key_Tab);
        QCOMPARE(f.editor.text(), QStringLiteral("(long);"));
        QCOMPARE(caret(f.editor), 6L);
    }

    void indentationReprise()
    {
        Fixture f;
        QTest::keyClicks(&f.editor, QStringLiteral("  "));
        f.type(QStringLiteral("blk"));
        QCOMPARE(f.editor.text(), QStringLiteral("  if x:\n      pass\n  fin"));
        QTest::keyClick(&f.editor, Qt::Key_Tab);
        QCOMPARE(selectedTexts(f.editor), QStringList{QStringLiteral("pass")});

        // Tabulations réelles et fins de ligne Windows.
        Fixture g;
        g.editor.setIndentationsUseTabs(true);
        g.editor.setEolMode(QsciScintilla::EolWindows);
        g.type(QStringLiteral("blk"));
        QCOMPARE(g.editor.text(), QStringLiteral("if x:\r\n\tpass\r\nfin"));
    }

    void echapEtTabNormal()
    {
        Fixture f;
        f.type(QStringLiteral("call"));
        QVERIFY(f.editor.snippetSession()->isActive());
        QTest::keyClick(&f.editor, Qt::Key_Escape);
        QVERIFY(!f.editor.snippetSession()->isActive());
        QCOMPARE(selectedTexts(f.editor), QStringList{QStringLiteral("a")});   // sélection gardée

        // Sans préfixe connu, Tab garde son rôle.
        Fixture g;
        g.type(QStringLiteral("rien"));
        QCOMPARE(g.editor.text(), QStringLiteral("rien    "));
        Fixture h;
        h.type(QStringLiteral("plain"));
        QCOMPARE(h.editor.text(), QStringLiteral("bonjour"));
        QVERIFY(!h.editor.snippetSession()->isActive());
    }

    // Le curseur déplacé est vu au dessin suivant (SCN_UPDATEUI) : éditeur affiché.
    void curseurSortiDuSnippet()
    {
        Fixture f;
        f.editor.show();
        if (!QTest::qWaitForWindowExposed(&f.editor))
            QSKIP("éditeur non affichable sur cette plateforme");
        f.editor.setText(QStringLiteral("\nsuite"));
        f.editor.setCursorPosition(0, 0);
        f.type(QStringLiteral("call"));
        QVERIFY(f.editor.snippetSession()->isActive());
        QTest::qWait(20);
        QVERIFY(f.editor.snippetSession()->isActive());   // le dessin ne l'arrête pas
        f.editor.setCursorPosition(1, 2);
        QTRY_VERIFY(!f.editor.snippetSession()->isActive());
        // Annuler met fin au snippet aussi.
        f.editor.setCursorPosition(0, 0);
        f.type(QStringLiteral("call"));
        QVERIFY(f.editor.snippetSession()->isActive());
        f.editor.undo();
        QVERIFY(!f.editor.snippetSession()->isActive());
    }

    void plusieursCurseursPasDeSnippet()
    {
        Fixture f;
        f.editor.setText(QStringLiteral("aff\naff"));
        MultiCursor::setRanges(&f.editor, {MultiCursor::Range{3, 3}, MultiCursor::Range{7, 7}}, 0);
        QVERIFY(!f.editor.expandSnippet());
    }

    // Dans la fenêtre : échap termine le snippet sans passer par « une seule sélection ».
    void echapDansLaFenetre()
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
        QTest::keyClicks(e, QStringLiteral("class"));
        QTest::keyClick(e, Qt::Key_Tab);
        QCOMPARE(MultiCursor::ranges(e).size(), 2);
        QTest::keyClick(e, Qt::Key_Escape);
        QVERIFY(!e->snippetSession()->isActive());
        QCOMPARE(MultiCursor::ranges(e).size(), 2);   // le snippet seul s'arrête
        QTest::keyClick(e, Qt::Key_Escape);
        QCOMPARE(MultiCursor::ranges(e).size(), 1);   // puis échap habituel
    }
};

QTEST_MAIN(TestSnippetSession)
#include "tst_snippetsession.moc"
