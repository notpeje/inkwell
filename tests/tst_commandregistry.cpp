// Tests de CommandRegistry : enregistrement, exécution, menus ; commandes de la fenêtre.

#include "app/CommandRegistry.h"
#include "app/KeymapManager.h"
#include "app/MainWindow.h"
#include "ui/AppStyle.h"
#include "ui/MenuButton.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"

#include <QAction>
#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QTemporaryDir>
#include <QTabBar>
#include <QTest>

class TestCommandRegistry : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void enregistrerEtLancer()
    {
        CommandRegistry registry;
        int runs = 0;
        QAction *a = registry.add(QStringLiteral("core:save"), QStringLiteral("Enregistrer"), [&runs] { ++runs; });
        QVERIFY(a);
        QCOMPARE(a->text(), QStringLiteral("Enregistrer"));
        QCOMPARE(a->data().toString(), QStringLiteral("core:save"));
        QVERIFY(registry.contains(QStringLiteral("core:save")));
        QCOMPARE(registry.action(QStringLiteral("core:save")), a);
        QCOMPARE(registry.title(QStringLiteral("core:save")), QStringLiteral("Enregistrer"));

        QVERIFY(registry.run(QStringLiteral("core:save")));
        QCOMPARE(runs, 1);
        a->trigger();   // raccourci ou menu : même chemin
        QCOMPARE(runs, 2);
    }

    void inconnueOuDesactivee()
    {
        CommandRegistry registry;
        int runs = 0;
        QAction *a = registry.add(QStringLiteral("x:y"), QStringLiteral("X"), [&runs] { ++runs; });
        QVERIFY(!registry.run(QStringLiteral("x:z")));
        QVERIFY(!registry.action(QStringLiteral("x:z")));
        QVERIFY(registry.title(QStringLiteral("x:z")).isEmpty());
        a->setEnabled(false);
        QVERIFY(!registry.run(QStringLiteral("x:y")));
        QCOMPARE(runs, 0);
    }

    void doublonEtIdentifiantVideRefuses()
    {
        CommandRegistry registry;
        QVERIFY(registry.add(QStringLiteral("a:b"), QStringLiteral("1"), {}));
        QTest::ignoreMessage(QtWarningMsg, "CommandRegistry : identifiant vide ou en double : a:b");
        QVERIFY(!registry.add(QStringLiteral("a:b"), QStringLiteral("2"), {}));
        QTest::ignoreMessage(QtWarningMsg, "CommandRegistry : identifiant vide ou en double : ");
        QVERIFY(!registry.add(QString(), QStringLiteral("3"), {}));
        QCOMPARE(registry.ids(), QStringList{QStringLiteral("a:b")});
        QCOMPARE(registry.title(QStringLiteral("a:b")), QStringLiteral("1"));
    }

    void ordreDEnregistrement()
    {
        CommandRegistry registry;
        const QStringList ids = {QStringLiteral("c:c"), QStringLiteral("a:a"), QStringLiteral("b:b")};
        for (const QString &id : ids)
            registry.add(id, id, {});
        QCOMPARE(registry.ids(), ids);
        QCOMPARE(registry.actions().size(), 3);
        QCOMPARE(registry.actions().at(1)->data().toString(), QStringLiteral("a:a"));
    }

    void menuDepuisLeRegistre()
    {
        CommandRegistry registry;
        registry.add(QStringLiteral("a:un"), QStringLiteral("Un"), {});
        registry.add(QStringLiteral("a:deux"), QStringLiteral("Deux"), {});
        QMenu menu;
        QTest::ignoreMessage(QtWarningMsg, "CommandRegistry : commande inconnue dans un menu : a:trois");
        registry.fillMenu(&menu, {QStringLiteral("a:deux"), QStringLiteral("-"), QStringLiteral("a:un"),
                                  QStringLiteral("a:trois")});
        const QList<QAction *> items = menu.actions();
        QCOMPARE(items.size(), 3);
        QCOMPARE(items.at(0), registry.action(QStringLiteral("a:deux")));
        QVERIFY(items.at(1)->isSeparator());
        QCOMPARE(items.at(2), registry.action(QStringLiteral("a:un")));
    }

    // La fenêtre : chaque commande des menus et des raccourcis par défaut existe,
    // et les menus sont bien ceux du registre.
    void commandesDeLaFenetre()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        CommandRegistry *registry = window.commands();

        for (const auto &[title, ids] : MainWindow::menuLayout())
            for (const QString &id : ids)
                QVERIFY2(id == QLatin1String("-") || registry->contains(id), qPrintable(id));
        for (const KeymapManager::Binding &b : KeymapManager::defaultBindings())
            QVERIFY2(registry->contains(b.first), qPrintable(b.first));

        const QList<QAction *> menus = window.mainMenu()->actions();
        QCOMPARE(menus.size(), MainWindow::menuLayout().size());
        QVERIFY(menus.first()->menu()->actions().contains(registry->action(QStringLiteral("core:save"))));
        QCOMPARE(registry->action(QStringLiteral("core:save"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+S")));
        // Toutes les actions sont aussi sur la fenêtre : leurs raccourcis y sont actifs.
        for (QAction *a : registry->actions())
            QVERIFY(window.actions().contains(a));
    }

    // Bouton ☰ : en haut de l'arbre, à gauche des onglets si l'arbre est caché ; alt seul.
    void boutonMenu()
    {
        QApplication::setStyle(new AppStyle);   // place du bouton à gauche des onglets
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        window.show();
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window))
            QSKIP("fenêtre non activable sur cette plateforme");
        QVERIFY(window.menuButton()->isVisible());   // sans projet ni onglet
        QVERIFY(window.editorTabs()->isAncestorOf(window.menuButton()));
        window.openProject(tmp.path());
        QVERIFY(window.menuButton()->isVisible());
        QVERIFY(!window.editorTabs()->isAncestorOf(window.menuButton()));
        window.commands()->run(QStringLiteral("tree-view:toggle"));
        QVERIFY(window.menuButton()->isVisible());
        QVERIFY(window.editorTabs()->isAncestorOf(window.menuButton()));
        // Les onglets commencent après le bouton.
        window.editorTabs()->newFile();
        QTRY_VERIFY(window.editorTabs()->findChild<QTabBar *>()->x() >= window.menuButton()->geometry().right());

        QWidget *editor = window.editorTabs()->currentEditor();
        editor->setFocus();
        QTest::keyPress(editor, Qt::Key_Alt);
        QTest::keyRelease(editor, Qt::Key_Alt);
        QVERIFY(window.mainMenu()->isVisible());
        window.mainMenu()->close();
        // Alt avec une autre touche ou un clic : pas de menu.
        QTest::keyClick(editor, Qt::Key_F3, Qt::AltModifier);
        QVERIFY(!window.mainMenu()->isVisible());
        QTest::keyPress(editor, Qt::Key_Alt);
        QTest::mouseClick(window.editorTabs()->currentEditor()->viewport(), Qt::LeftButton);
        QTest::keyRelease(editor, Qt::Key_Alt);
        QVERIFY(!window.mainMenu()->isVisible());
    }

    void commandeNouveauFichierEtOnglets()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        CommandRegistry *registry = window.commands();
        QVERIFY(registry->run(QStringLiteral("application:new-file")));
        QVERIFY(registry->run(QStringLiteral("application:new-file")));
        QCOMPARE(window.editorTabs()->count(), 2);
        QCOMPARE(window.editorTabs()->currentIndex(), 1);
        QVERIFY(registry->run(QStringLiteral("pane:show-next-item")));
        QCOMPARE(window.editorTabs()->currentIndex(), 0);
        QVERIFY(registry->run(QStringLiteral("pane:show-previous-item")));
        QCOMPARE(window.editorTabs()->currentIndex(), 1);
    }

    // Une vraie frappe dans l'éditeur atteint les commandes de la fenêtre : QScintilla
    // ne garde pas pour lui les combinaisons avec ctrl.
    void raccourcisDepuisLEditeur()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        EditorTabs *tabs = window.editorTabs();
        tabs->newFile();
        tabs->newFile();
        window.show();
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window))
            QSKIP("fenêtre non activable sur cette plateforme");
        tabs->currentEditor()->setFocus();
        QCOMPARE(tabs->currentIndex(), 1);
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_PageDown, Qt::ControlModifier);
        QCOMPARE(tabs->currentIndex(), 0);
        // ctrl-tab (comme Pulsar) : onglet utilisé juste avant, ici le 1 ; ctrl maintenu,
        // un second ctrl-tab descend encore dans la liste ; relâcher ctrl valide.
        tabs->newFile();   // onglet 2, ordre d'utilisation : 2, 0, 1
        QCOMPARE(tabs->currentIndex(), 2);
        QWidget *w = tabs->currentEditor();
        w->setFocus();
        // keyPress seul : ctrl n'est pas relâché entre les deux tab (keyClick le relâcherait).
        QTest::keyPress(w, Qt::Key_Tab, Qt::ControlModifier);
        QCOMPARE(tabs->currentIndex(), 0);
        QTest::keyPress(QApplication::focusWidget(), Qt::Key_Tab, Qt::ControlModifier);
        QCOMPARE(tabs->currentIndex(), 1);
        QTest::keyRelease(QApplication::focusWidget(), Qt::Key_Control);
        tabs->currentEditor()->setFocus();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab, Qt::ControlModifier);
        QTest::keyRelease(QApplication::focusWidget(), Qt::Key_Control);
        QCOMPARE(tabs->currentIndex(), 2);   // ordre devenu 1, 2, 0
        tabs->currentEditor()->setFocus();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Backtab, Qt::ControlModifier | Qt::ShiftModifier);
        QTest::keyRelease(QApplication::focusWidget(), Qt::Key_Control);
        QCOMPARE(tabs->currentIndex(), 0);   // ctrl-shift-tab : le plus ancien
        tabs->currentEditor()->setFocus();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(tabs->count(), 2);

        // ctrl-n crée un onglet ; ctrl-w le ferme (sans titre et non modifié : pas de question).
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_N, Qt::ControlModifier);
        QCOMPARE(tabs->count(), 3);
        tabs->currentEditor()->setFocus();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_F4, Qt::ControlModifier);   // comme ctrl-w
        QCOMPARE(tabs->count(), 2);

        // Une surcharge de config.json s'applique aussi à la frappe.
        window.keymap()->apply(QJsonDocument::fromJson(R"({"application:new-file": "f2"})").object());
        tabs->currentEditor()->setFocus();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_F2);
        QCOMPARE(tabs->count(), 3);
        tabs->currentEditor()->setFocus();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_N, Qt::ControlModifier);
        QCOMPARE(tabs->count(), 3);
    }
};

QTEST_MAIN(TestCommandRegistry)
#include "tst_commandregistry.moc"
