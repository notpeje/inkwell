// Tests de la barre d'état (étape 14) : position du curseur et sélections, chemin affiché,
// fins de ligne (affichage, conversion, commandes), encodage, langage cliquable, éléments
// masqués sans éditeur, ordre dans la fenêtre et indicateur Git absent hors dépôt.

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "git/GitRepository.h"
#include "ui/EditorStatus.h"
#include "ui/GitBranchIndicator.h"
#include "ui/LanguageSelector.h"
#include "ui/MemoryIndicator.h"
#include "ui/StatusItem.h"

#include <QAction>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>

namespace {

QString writeFile(const QTemporaryDir &dir, const QString &name, const QByteArray &bytes)
{
    const QString path = dir.filePath(name);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write(bytes);
    return path;
}

} // namespace

class TestEditorStatus : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void positionDuCurseur()
    {
        EditorTab tab;
        tab.setText(QStringLiteral("première ligne\nété\ntroisième\n"));
        tab.setCursorPosition(0, 0);
        QCOMPARE(EditorStatus::cursorText(&tab), QStringLiteral("1:1"));
        // Colonne en caractères, pas en octets (« é » fait deux octets).
        tab.setCursorPosition(1, 3);
        QCOMPARE(EditorStatus::cursorText(&tab), QStringLiteral("2:4"));
    }

    void selection()
    {
        EditorTab tab;
        tab.setText(QStringLiteral("abc\ndéf\nghi\n"));
        tab.setSelection(0, 1, 0, 3);
        QCOMPARE(EditorStatus::cursorText(&tab), QStringLiteral("1:4 (1, 2)"));
        // Jusqu'au début de la ligne 3 : deux lignes, huit caractères.
        tab.setSelection(0, 0, 2, 0);
        QCOMPARE(EditorStatus::cursorText(&tab), QStringLiteral("3:1 (2, 8)"));
        // Plusieurs sélections.
        tab.setSelection(0, 0, 0, 1);
        tab.SendScintilla(QsciScintillaBase::SCI_ADDSELECTION, 5UL, 4L);
        QVERIFY(EditorStatus::cursorText(&tab).endsWith(QStringLiteral("(2 sélections)")));
    }

    void cheminAffiche()
    {
        QCOMPARE(EditorStatus::displayPath({}, {}), QStringLiteral("sans titre"));
        QCOMPARE(EditorStatus::displayPath(QStringLiteral("/p/src/a.cpp"), QStringLiteral("/p")),
                 QStringLiteral("src/a.cpp"));
        QCOMPARE(EditorStatus::displayPath(QStringLiteral("/autre/a.cpp"), QStringLiteral("/p")),
                 QStringLiteral("/autre/a.cpp"));
        QCOMPARE(EditorStatus::displayPath(QStringLiteral("/pp/a.cpp"), QStringLiteral("/p")),
                 QStringLiteral("/pp/a.cpp"));
        QCOMPARE(EditorStatus::displayPath(QDir::homePath() + QStringLiteral("/n.txt"), {}),
                 QStringLiteral("~/n.txt"));
    }

    void finsDeLigne()
    {
        QCOMPARE(EditorStatus::eolName(QsciScintilla::EolUnix), QStringLiteral("LF"));
        QCOMPARE(EditorStatus::eolName(QsciScintilla::EolWindows), QStringLiteral("CRLF"));
        QCOMPARE(EditorStatus::eolName(QsciScintilla::EolMac), QStringLiteral("CR"));
    }

    void suitLEditeur()
    {
        QTemporaryDir tmp;
        const QString crlf = writeFile(tmp, QStringLiteral("w.py"), "x = 1\r\n");
        const QString bad = writeFile(tmp, QStringLiteral("l.txt"), "caf\xe9\n");
        const QString binary = writeFile(tmp, QStringLiteral("b.bin"), "caf\xe9\x81\n");
        QStatusBar bar;
        EditorStatus status(&bar);
        status.setProjectDir(tmp.path());
        bar.show();
        QVERIFY(status.cursorItem()->isHidden());   // sans éditeur

        EditorTab tab;
        QVERIFY(tab.load(crlf));
        status.setEditor(&tab);
        QVERIFY(!status.cursorItem()->isHidden());
        QCOMPARE(status.pathItem()->text(), QStringLiteral("w.py"));
        QCOMPARE(status.eolItem()->text(), QStringLiteral("CRLF"));
        QCOMPARE(status.encodingItem()->text(), QStringLiteral("UTF-8"));
        QCOMPARE(status.languageItem()->text(), QStringLiteral("Python"));

        // Mises à jour en direct.
        tab.setCursorPosition(0, 0);
        QCOMPARE(status.cursorItem()->text(), QStringLiteral("1:1"));
        tab.setCursorPosition(0, 4);
        QCOMPARE(status.cursorItem()->text(), QStringLiteral("1:5"));
        tab.insert(QStringLiteral("y"));
        QCOMPARE(status.pathItem()->text(), QStringLiteral("w.py *"));
        tab.setLineEndings(QsciScintilla::EolUnix);
        QCOMPARE(status.eolItem()->text(), QStringLiteral("LF"));
        tab.forceLanguage(QString());
        QCOMPARE(status.languageItem()->text(), QStringLiteral("Texte brut"));

        EditorTab other;
        QVERIFY(other.load(bad));
        status.setEditor(&other);
        QCOMPARE(status.encodingItem()->text(), QStringLiteral("Latin-1"));
        QVERIFY(status.encodingItem()->isClickable());
        EditorTab unreadable;
        QVERIFY(unreadable.load(binary));
        status.setEditor(&unreadable);
        QVERIFY(status.encodingItem()->text().contains(QStringLiteral("⚠")));
        QVERIFY(!status.encodingItem()->isClickable());
        status.setEditor(&other);
        // L'ancien éditeur ne met plus rien à jour.
        tab.setCursorPosition(0, 0);
        QCOMPARE(status.pathItem()->text(), QStringLiteral("l.txt"));

        status.setEditor(nullptr);
        QVERIFY(status.pathItem()->text().isEmpty());
        QVERIFY(status.languageItem()->isHidden());
    }

    void messageTemporaireCacheLeChemin()
    {
        QStatusBar bar;
        EditorStatus status(&bar);
        bar.show();
        QVERIFY(QTest::qWaitForWindowExposed(&bar));
        // Éditeur arrivé pendant un message : chemin caché jusqu'à la fin du message.
        bar.showMessage(QStringLiteral("Prêt"));
        EditorTab tab;
        status.setEditor(&tab);
        QVERIFY(!status.pathItem()->isVisible());
        bar.clearMessage();
        QVERIFY(status.pathItem()->isVisible());
        QCOMPARE(status.pathItem()->text(), QStringLiteral("sans titre"));
    }

    void langageCliquable()
    {
        QStatusBar bar;
        EditorStatus status(&bar);
        EditorTab tab;
        status.setEditor(&tab);
        bar.show();
        QVERIFY(QTest::qWaitForWindowExposed(&bar));
        QSignalSpy spy(&status, &EditorStatus::languageClicked);
        QVERIFY(status.languageItem()->isClickable());
        QTest::mouseClick(status.languageItem(), Qt::LeftButton);
        QCOMPARE(spy.count(), 1);
        // Un élément non cliquable n'émet rien.
        QSignalSpy cursor(status.cursorItem(), &StatusItem::clicked);
        QTest::mouseClick(status.cursorItem(), Qt::LeftButton);
        QCOMPARE(cursor.count(), 0);
    }

    void dansLaFenetre()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        EditorStatus *status = window.editorStatus();
        QVERIFY(status);
        QVERIFY(status->cursorItem()->isHidden());   // aucun onglet

        // Ordre de droite : curseur, fins de ligne, encodage, langage, Git, mémoire.
        auto *memory = window.statusBar()->findChild<MemoryIndicator *>();
        QVERIFY(memory);
        const QString path = writeFile(tmp, QStringLiteral("a.cpp"), "int x;\r\n");
        window.openFile(path);
        QCOMPARE(status->editor(), window.editorTabs()->currentEditor());
        QVERIFY(status->cursorItem()->isVisible());
        const QList<QWidget *> order = {status->cursorItem(), status->eolItem(), status->encodingItem(),
                                        status->languageItem(), memory};
        for (qsizetype i = 1; i < order.size(); ++i)
            QVERIFY(order.at(i - 1)->x() < order.at(i)->x());

        // Commandes de conversion, dans le registre.
        QAction *lf = window.commands()->action(QStringLiteral("line-ending-selector:convert-to-LF"));
        QVERIFY(lf);
        QVERIFY(window.commands()->action(QStringLiteral("line-ending-selector:convert-to-CRLF")));
        lf->trigger();
        QCOMPARE(status->eolItem()->text(), QStringLiteral("LF"));

        // Clic sur le langage : choix du langage (ctrl-shift-l).
        QTest::mouseClick(status->languageItem(), Qt::LeftButton);
        QVERIFY(window.languageSelector());
        QVERIFY(window.languageSelector()->isOpen());
        window.languageSelector()->dismiss();

        // Tous les onglets fermés : plus rien.
        window.editorTabs()->currentEditor()->setModified(false);
        window.editorTabs()->closeCurrentTab();
        QVERIFY(status->cursorItem()->isHidden());
    }

    void gitAbsentHorsDepot()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        QVERIFY(!window.gitRepository());   // pas de dossier ouvert : rien de lancé
        QVERIFY(QDir(tmp.path()).mkdir(QStringLiteral("projet")));
        window.openProject(tmp.filePath(QStringLiteral("projet")));
        QVERIFY(window.gitRepository());
        QTest::qWait(500);
        // /tmp n'est pas un dépôt (sauf réglage inhabituel) : indicateur masqué.
        if (window.gitRepository()->isRepository())
            QSKIP("dossier temporaire dans un dépôt Git");
        QVERIFY(window.gitIndicator()->isHidden());
    }

    // Un message donné avant l'ouverture de la fenêtre (« Prêt ») ne s'écrit pas sur le chemin.
    void messageAvantOuverture()
    {
        QTemporaryDir dir;
        MainWindow window(dir.filePath(QStringLiteral("config.json")));
        window.openFile(writeFile(dir, QStringLiteral("a.txt"), "a\n"));
        window.statusBar()->showMessage(QStringLiteral("Prêt"));
        auto *path = window.findChild<EditorStatus *>()->pathItem();
        window.show();
        QVERIFY(!path->isVisible());
        window.statusBar()->clearMessage();
        QVERIFY(path->isVisible());
        window.statusBar()->showMessage(QStringLiteral("Autre"));
        QVERIFY(!path->isVisible());
    }
};

QTEST_MAIN(TestEditorStatus)
#include "tst_editorstatus.moc"
