// Barre des applis : passage d'un espace à l'autre, commandes selon l'appli affichée.

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/Theme.h"
#include "opencode/AgentSpace.h"
#include "opencode/AgentTree.h"
#include "ui/AppBar.h"
#include "ui/AppColorIndicator.h"
#include "ui/AppColorMenu.h"
#include "ui/EditorStatus.h"
#include "ui/MenuButton.h"
#include "ui/ThemeIndicator.h"

#include <QAction>
#include <QColorDialog>
#include <QFile>
#include <QLineEdit>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class TestAppBar : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;
    std::unique_ptr<MainWindow> m_window;

    void click(AppBar::App app) { QTest::mouseClick(m_window->appBar()->button(app), Qt::LeftButton); }
    bool enabled(const char *id) const { return m_window->commands()->action(QLatin1String(id))->isEnabled(); }

private Q_SLOTS:
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_tmp->filePath(QStringLiteral("xdg"))));
        QVERIFY(QDir().mkpath(m_tmp->filePath(QStringLiteral("cahier"))));
        QFile f(m_tmp->filePath(QStringLiteral("config.json")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{ // mes réglages\n \"notebook\": { \"path\": \"" + m_tmp->filePath(QStringLiteral("cahier")).toUtf8() + "\" } }");
        f.close();
        m_window = std::make_unique<MainWindow>(f.fileName());
        m_window->show();
    }
    void cleanup()
    {
        m_window.reset();
        m_tmp.reset();
    }

    void passerDeLUnALAutre()
    {
        AppBar *bar = m_window->appBar();
        QCOMPARE(bar->current(), AppBar::App::Code);
        QVERIFY(!m_window->agentSpace());
        click(AppBar::App::Agents);
        QCOMPARE(m_window->activeApp(), m_window->agentSpace());
        QCOMPARE(bar->current(), AppBar::App::Agents);
        QVERIFY(bar->button(AppBar::App::Agents)->isChecked());
        QVERIFY(!bar->button(AppBar::App::Code)->isChecked());
        QVERIFY(m_window->menuButton()->isVisible());
        click(AppBar::App::Notebook);
        QVERIFY(m_window->inNotebook());
        QCOMPARE(bar->current(), AppBar::App::Notebook);
        click(AppBar::App::Notebook);   // déjà là : ne bascule pas
        QVERIFY(m_window->inNotebook());
        click(AppBar::App::Code);
        QVERIFY(m_window->inCode());
        // Même appli gardée d'une fois à l'autre.
        AgentSpace *agents = m_window->agentSpace();
        click(AppBar::App::Agents);
        QCOMPARE(m_window->agentSpace(), agents);
        click(AppBar::App::Agents);   // déjà là : ne bascule pas
        QCOMPARE(m_window->activeApp(), agents);
    }

    void raccourcis()
    {
        m_window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
        QTest::keyClick(m_window.get(), Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(m_window->agentSpace());
        QCOMPARE(m_window->activeApp(), m_window->agentSpace());
        QTest::keyClick(m_window.get(), Qt::Key_I, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(m_window->inCode());
        // Deux fois ctrl-shift-a : les agents, puis le code. Depuis le cahier, les agents.
        QTest::keyClick(m_window.get(), Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(m_window->activeApp(), m_window->agentSpace());
        QTest::keyClick(m_window.get(), Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(m_window->inCode());
        click(AppBar::App::Notebook);
        QVERIFY(m_window->inNotebook());
        QTest::keyClick(m_window.get(), Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(m_window->activeApp(), m_window->agentSpace());
    }

    void couleurDeChaqueAppli()
    {
        const auto window = [] { return QApplication::palette().color(QPalette::Window); };
        const auto of = [](const QString &id) { return Theme::byName(id).applicationPalette().color(QPalette::Window); };
        const QColor code = window();
        QCOMPARE(code, of(QStringLiteral("minuit")));
        click(AppBar::App::Agents);
        QCOMPARE(window(), of(QStringLiteral("sous-bois")));
        QVERIFY(m_window->config()->load());   // config relue : la couleur reste
        QCOMPARE(window(), of(QStringLiteral("sous-bois")));
        click(AppBar::App::Notebook);
        QCOMPARE(window(), of(QStringLiteral("chocolat")));
        click(AppBar::App::Code);
        QCOMPARE(window(), code);
    }

    void changerLaCouleur()
    {
        const auto window = [] { return QApplication::palette().color(QPalette::Window); };
        const auto menu = [this] { return m_window->findChild<AppColorMenu *>(); };
        const auto pick = [&menu](const QString &value) {
            for (QAction *action : menu()->actions()) {
                if (action->data().toString() == value) {
                    action->trigger();
                    menu()->close();
                    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                    return true;
                }
            }
            return false;
        };
        const QColor code = window();
        const QString codeTheme = m_window->config()->themeName();
        // Dans le code : le thème du code, pas de couleur d'appli.
        auto *indicator = m_window->findChild<AppColorIndicator *>();
        auto *theme = m_window->findChild<ThemeIndicator *>();
        QVERIFY(indicator && indicator->isHidden() && theme->isVisible());
        QVERIFY(!enabled("app:color"));

        const QString plum = QStringLiteral("#3d1c3f");
        for (const auto &[app, target] : {std::pair{AppBar::App::Agents, AppColor::App::Agents},
                                          std::pair{AppBar::App::Notebook, AppColor::App::Notebook}}) {
            click(app);
            QVERIFY(indicator->isVisible() && !theme->isVisible());
            QCOMPARE(indicator->text(), AppColor::displayName(AppColor::original(target)));
            QTest::mouseClick(indicator, Qt::LeftButton);
            QVERIFY(menu());
            QVERIFY(pick(plum));
            QVERIFY(!menu());
            QCOMPARE(m_window->config()->appColor(target), plum);
            QCOMPARE(indicator->text(), QStringLiteral("Prune"));
            QCOMPARE(m_window->config()->themeName(), codeTheme);
            QCOMPARE(window(), AppColor::theme(plum).windowBackground);
            // Appliquée aussitôt à l'appli affichée, puis retour à l'origine.
            QVERIFY(m_window->commands()->run(QStringLiteral("app:color")));
            QVERIFY(pick(QStringLiteral("#f5ecd9")));
            QCOMPARE(window(), AppColor::theme(QStringLiteral("#f5ecd9")).windowBackground);
            QVERIFY(m_window->commands()->run(QStringLiteral("app:color")));
            QVERIFY(pick(AppColor::original(target)));
            QCOMPARE(window(), Theme::byName(AppColor::original(target)).windowBackground);
        }
        click(AppBar::App::Code);
        QCOMPARE(window(), code);
        QVERIFY(indicator->isHidden() && theme->isVisible());
        // Les commentaires du fichier sont gardés.
        QFile f(m_window->config()->path());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray json = f.readAll();
        QVERIFY(json.contains("// mes réglages"));
    }

    void couleurLibre()
    {
        click(AppBar::App::Agents);
        QVERIFY(m_window->commands()->run(QStringLiteral("app:color")));
        auto *menu = m_window->findChild<AppColorMenu *>();
        QVERIFY(menu);
        menu->actions().last()->trigger();
        auto *dialog = m_window->findChild<QColorDialog *>();
        QVERIFY(dialog);
        Q_EMIT dialog->colorSelected(QColor(0x10, 0x50, 0x20));
        dialog->close();
        menu->close();
        QCOMPARE(m_window->config()->appColor(AppColor::App::Agents), QStringLiteral("#105020"));
    }

    void commandesEnVeille()
    {
        QVERIFY(m_window->commands()->run(QStringLiteral("application:new-file")));
        EditorTab *editor = m_window->editorTabs()->currentEditor();
        editor->setText(QStringLiteral("intact"));
        click(AppBar::App::Agents);
        for (const char *id : {"terminal:toggle", "ai:check-selection", "tree-view:toggle", "git:changes", "notebook:table"})
            QVERIFY2(!enabled(id), id);
        for (const char *id : {"application:quit", "app:code", "notebook:toggle", "command-palette:toggle", "core:save", "core:close"})
            QVERIFY2(enabled(id), id);
        // Les commandes d'édition vont aux onglets de l'appli, jamais à l'onglet caché.
        QVERIFY(m_window->commands()->run(QStringLiteral("core:close")));
        QVERIFY(m_window->commands()->run(QStringLiteral("core:select-all")));
        QVERIFY(m_window->commands()->run(QStringLiteral("core:cut")));
        QCOMPARE(m_window->editorTabs()->count(), 1);
        QCOMPARE(editor->text(), QStringLiteral("intact"));

        click(AppBar::App::Code);
        for (const char *id : {"core:save", "core:undo", "core:close", "editor:delete-line", "terminal:toggle"})
            QVERIFY2(enabled(id), id);
        QVERIFY(!enabled("notebook:table"));
        editor->setModified(false);
    }

    void barreMasquee()
    {
        QVERIFY(m_window->commands()->run(QStringLiteral("app-bar:toggle")));
        QVERIFY(m_window->appBar()->isHidden());
        QVERIFY(m_window->commands()->run(QStringLiteral("app:agents")));
        QVERIFY(m_window->activeApp());
    }
};

QTEST_MAIN(TestAppBar)
#include "tst_appbar.moc"
