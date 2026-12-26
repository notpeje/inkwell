// Tests de SymbolList, des popups ctrl-r et ctrl-g, et de FileActions (créer, renommer,
// corbeille) : les onglets suivent, rien n'est écrasé.

#include "app/CommandRegistry.h"
#include "app/FileActions.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"
#include "editor/EditorTabs.h"
#include "editor/SymbolList.h"
#include "project/FileTree.h"
#include "ui/GoToLine.h"
#include "ui/SymbolSelector.h"

#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QMenu>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

QStringList names(const QString &language, const char *text)
{
    QStringList list;
    for (const SymbolList::Symbol &s : SymbolList::parse(language, QString::fromUtf8(text)))
        list << (s.container.isEmpty() ? QString() : s.container + QLatin1Char('.')) + s.name + QLatin1Char(':')
                    + QString::number(s.line + 1);
    return list;
}

} // namespace

class TestNavigation : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void symbolesPython()
    {
        QCOMPARE(names(QStringLiteral("python"),
                       "class A(B):\n"
                       "    \"\"\"def faux():\n"
                       "    class Faux:\n"
                       "    \"\"\"\n"
                       "    async def été(self):\n"
                       "        def interne(): pass\n"
                       "    def b(self): return '\"\"\"'\n"
                       "# def non():\n"
                       "def c():  # '''\n"
                       "    x = 'def z():'\n"
                       "class D: pass\n"),
                 (QStringList{"A:1", "A.été:5", "A.été.interne:6", "A.b:7", "c:9", "D:11"}));
    }

    void symbolesBash()
    {
        QCOMPARE(names(QStringLiteral("bash"),
                       "#!/bin/bash\n"
                       "un() {\n}\n"
                       "function deux-bis {\n}\n"
                       "function trois() { :; }\n"
                       "cat <<-'FIN'\n"
                       "faux() {\n"
                       "\tFIN\n"
                       "grep x <<< \"$y\"\n"
                       "# non() {\n"
                       "a=$(date)\n"
                       "quatre ()\r\n{\n}\n"),
                 (QStringList{"un:2", "deux-bis:4", "trois:6", "quatre:13"}));
        QVERIFY(!SymbolList::supports(QStringLiteral("java")));
    }

    void ligneEtColonne()
    {
        QCOMPARE(GoToLine::parse(QStringLiteral("42")), (std::pair{42, 1}));
        QCOMPARE(GoToLine::parse(QStringLiteral(" :42:7 ")), (std::pair{42, 7}));
        QCOMPARE(GoToLine::parse(QStringLiteral("42:")), (std::pair{42, 1}));
        QVERIFY(!GoToLine::parse(QStringLiteral("abc")));
        QVERIFY(!GoToLine::parse({}));
        EditorTab e;
        e.setText(QStringLiteral("un\ndéux\n"));
        int line = 0, column = 0;
        e.goTo(1, 3);
        e.getCursorPosition(&line, &column);
        QCOMPARE(std::pair(line, column), std::pair(1, 3));
        e.goTo(1, 99);
        e.getCursorPosition(&line, &column);
        QCOMPARE(std::pair(line, column), std::pair(1, 4));
        e.goTo(99, 0);
        e.getCursorPosition(&line, &column);
        QCOMPARE(line, 2);
    }

    void popupsDeLaFenetre()
    {
        QTemporaryDir tmp;
        writeFile(tmp.filePath("a.py"), "x = 1\nclass A:\n    def lire(self): pass\n");
        MainWindow window(tmp.filePath("config.json"));
        window.show();
        window.openFile(tmp.filePath("a.py"));
        EditorTab *e = window.editorTabs()->currentEditor();
        int line = 0, column = 0;
        QVERIFY(window.commands()->run(QStringLiteral("symbols-view:toggle-file-symbols")));
        QVERIFY(window.symbolSelector()->isOpen());
        QCOMPARE(window.symbolSelector()->rowCount(), 2);
        window.symbolSelector()->field()->setText(QStringLiteral("lir"));
        window.symbolSelector()->acceptCurrent();
        e->getCursorPosition(&line, &column);
        QCOMPARE(std::pair(line, column), std::pair(2, 8));
        QVERIFY(window.commands()->run(QStringLiteral("go-to-line:toggle")));
        QCOMPARE(window.goToLine()->rowCount(), 0);
        window.goToLine()->field()->setText(QStringLiteral("1:3"));
        QCOMPARE(window.goToLine()->rowCount(), 1);
        window.goToLine()->acceptCurrent();
        e->getCursorPosition(&line, &column);
        QCOMPARE(std::pair(line, column), std::pair(0, 2));
    }

    void creerEtRenommer()
    {
        QTemporaryDir tmp;
        QWidget window;
        EditorTabs tabs(&window);
        EditorColumns columns{&tabs};
        FileActions actions(&columns, &window);
        QSignalSpy errors(&actions, &FileActions::errorOccurred);
        QString answer;
        actions.setNameAsker([&answer](const QString &, const QString &) { return answer; });

        answer = QStringLiteral("a.txt");
        actions.newFile(tmp.path());
        QVERIFY(QFile::exists(tmp.filePath("a.txt")));
        writeFile(tmp.filePath("a.txt"), "contenu");
        actions.newFile(tmp.path());   // déjà là : refusé, contenu gardé
        QCOMPARE(errors.count(), 1);
        for (const char *bad : {"../x", "..", " "}) {
            answer = QString::fromLatin1(bad);
            actions.newFile(tmp.path());
        }
        QCOMPARE(errors.count(), 4);
        answer = QStringLiteral("sous");
        actions.newFolder(tmp.path());
        QVERIFY(QDir(tmp.filePath("sous")).exists());

        // Fichier ouvert et modifié : l'onglet suit, le texte aussi.
        EditorTab *e = tabs.openFile(tmp.filePath("a.txt"));
        e->insertAt(QStringLiteral("x"), 0, 0);
        answer = QStringLiteral("b.py");
        actions.rename(tmp.filePath("a.txt"));
        QCOMPARE(e->filePath(), EditorTab::normalizedPath(tmp.filePath("b.py")));
        QCOMPARE(e->language(), QStringLiteral("python"));
        QVERIFY(e->isModified());
        // Dossier : les fichiers ouverts dedans suivent.
        writeFile(tmp.filePath("sous/c.txt"), "c");
        writeFile(tmp.filePath("sous-autre.txt"), "c");
        EditorTab *inside = tabs.openFile(tmp.filePath("sous/c.txt"));
        EditorTab *beside = tabs.openFile(tmp.filePath("sous-autre.txt"));
        answer = QStringLiteral("dessous");
        actions.rename(tmp.filePath("sous"));
        QCOMPARE(inside->filePath(), EditorTab::normalizedPath(tmp.filePath("dessous/c.txt")));
        QCOMPARE(beside->filePath(), EditorTab::normalizedPath(tmp.filePath("sous-autre.txt")));
        // Vers un nom pris : refusé.
        answer = QStringLiteral("sous-autre.txt");
        actions.rename(tmp.filePath("b.py"));
        QCOMPARE(errors.count(), 5);
        QVERIFY(QFile::exists(tmp.filePath("b.py")));
        // Lien : renommé seul, sa cible et l'onglet restent.
        QVERIFY(QFile::link(tmp.filePath("dessous/c.txt"), tmp.filePath("lien")));
        answer = QStringLiteral("lien2");
        actions.rename(tmp.filePath("lien"));
        QVERIFY(QFileInfo(tmp.filePath("lien2")).isSymLink());
        QCOMPARE(inside->filePath(), EditorTab::normalizedPath(tmp.filePath("dessous/c.txt")));
    }

    void corbeille()
    {
        // Corbeille du test dans son propre dossier.
        QTemporaryDir tmp;
        const QByteArray old = qgetenv("XDG_DATA_HOME");
        qputenv("XDG_DATA_HOME", tmp.filePath("data").toUtf8());
        QWidget window;
        EditorTabs tabs(&window);
        EditorColumns columns{&tabs};
        FileActions actions(&columns, &window);
        const QString path = tmp.filePath("a.txt");
        writeFile(path, "précieux");
        actions.setConfirmer([](const QString &) { return false; });
        actions.trash(path);
        QVERIFY(QFile::exists(path));
        actions.setConfirmer([](const QString &) { return true; });
        // Un lien va à la corbeille sans sa cible.
        QVERIFY(QFile::link(path, tmp.filePath("lien")));
        actions.trash(tmp.filePath("lien"));
        QVERIFY(QFile::exists(path));
        QSignalSpy errors(&actions, &FileActions::errorOccurred);
        actions.trash(path);
        qputenv("XDG_DATA_HOME", old);
        if (old.isEmpty())
            qunsetenv("XDG_DATA_HOME");
        QVERIFY(QFile::exists(path) == (errors.count() > 0));   // jamais effacé sans corbeille
    }

    void menuDeLArborescence()
    {
        QTemporaryDir tmp;
        writeFile(tmp.filePath("a.txt"), "a");
        FileTree tree;
        tree.setRootPath(tmp.path());
        QTRY_VERIFY(tree.indexOf(tmp.filePath("a.txt")).isValid());
        QSignalSpy rename(&tree, &FileTree::renameRequested);
        QSignalSpy trash(&tree, &FileTree::trashRequested);
        QCOMPARE(tree.contextMenuFor({})->actions().size(), 4);   // racine : ni renommer ni corbeille
        QVERIFY(tree.contextMenuFor(tree.indexOf(tmp.filePath("a.txt")))->actions().size() > 4);
        tree.reveal(tmp.filePath("a.txt"));
        QTest::keyClick(&tree, Qt::Key_F2);
        QTest::keyClick(&tree, Qt::Key_Delete);
        QCOMPARE(rename.count(), 1);
        QCOMPARE(trash.count(), 1);
        QCOMPARE(trash.first().first().toString(), tmp.filePath("a.txt"));
    }
};

QTEST_MAIN(TestNavigation)
#include "tst_navigation.moc"
