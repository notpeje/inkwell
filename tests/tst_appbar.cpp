// Barre des applis : passage d'un espace à l'autre, commandes de l'éditeur mises en veille,
// réglages ouverts au bon endroit.

#include "app/AppSpace.h"
#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/Theme.h"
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
        QVERIFY(!m_window->transferSpace());
        QVERIFY(!m_window->mailSpace());
        click(AppBar::App::Transfer);
        QCOMPARE(m_window->activeApp(), m_window->transferSpace());
        QCOMPARE(bar->current(), AppBar::App::Transfer);
        QVERIFY(bar->button(AppBar::App::Transfer)->isChecked());
        QVERIFY(!bar->button(AppBar::App::Code)->isChecked());
        QVERIFY(m_window->menuButton()->isVisible());
        click(AppBar::App::Notebook);
        QVERIFY(m_window->inNotebook());
        QCOMPARE(bar->current(), AppBar::App::Notebook);
        click(AppBar::App::Notebook);   // déjà là : ne bascule pas
        QVERIFY(m_window->inNotebook());
        click(AppBar::App::Mail);
        QCOMPARE(m_window->activeApp(), m_window->mailSpace());
        click(AppBar::App::Code);
        QVERIFY(m_window->inCode());
        // Même appli gardée d'une fois à l'autre.
        AppSpace *mail = m_window->mailSpace();
        click(AppBar::App::Mail);
        QCOMPARE(m_window->mailSpace(), mail);
    }

    void couleurDeChaqueAppli()
    {
        const auto window = [] { return QApplication::palette().color(QPalette::Window); };
        const auto of = [](const QString &id) { return Theme::byName(id).applicationPalette().color(QPalette::Window); };
        const QColor code = window();
        click(AppBar::App::Transfer);
        QCOMPARE(window(), of(QStringLiteral("transferts")));
        QVERIFY(m_window->config()->load());   // config relue : la couleur reste
        QCOMPARE(window(), of(QStringLiteral("transferts")));
        click(AppBar::App::Mail);
        QCOMPARE(window(), of(QStringLiteral("mail")));
        click(AppBar::App::Notebook);
        QCOMPARE(window(), of(QStringLiteral("cahier")));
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
        for (const auto &[app, target] : {std::pair{AppBar::App::Transfer, AppColor::App::Transfer},
                                          std::pair{AppBar::App::Mail, AppColor::App::Mail},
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
        // La section du mail a gardé tous ses champs, et les commentaires du fichier aussi.
        QFile f(m_window->config()->path());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray json = f.readAll();
        QVERIFY(json.contains("\"imapHost\""));
        QVERIFY(json.contains("// mes réglages"));
    }

    void couleurLibre()
    {
        click(AppBar::App::Mail);
        QVERIFY(m_window->commands()->run(QStringLiteral("app:color")));
        auto *menu = m_window->findChild<AppColorMenu *>();
        QVERIFY(menu);
        menu->actions().last()->trigger();
        auto *dialog = m_window->findChild<QColorDialog *>();
        QVERIFY(dialog);
        Q_EMIT dialog->colorSelected(QColor(0x10, 0x50, 0x20));
        dialog->close();
        menu->close();
        QCOMPARE(m_window->config()->appColor(AppColor::App::Mail), QStringLiteral("#105020"));
    }

    void commandesEnVeille()
    {
        QVERIFY(m_window->commands()->run(QStringLiteral("application:new-file")));
        EditorTab *editor = m_window->editorTabs()->currentEditor();
        editor->setText(QStringLiteral("intact"));
        click(AppBar::App::Transfer);
        for (const char *id : {"core:save", "core:undo", "core:close", "editor:delete-line", "terminal:toggle", "ai:check-selection"})
            QVERIFY2(!enabled(id), id);
        for (const char *id : {"application:quit", "app:code", "notebook:toggle", "command-palette:toggle"})
            QVERIFY2(enabled(id), id);
        // Les touches vont au champ, pas à l'onglet caché.
        auto *field = m_window->transferSpace()->findChild<QLineEdit *>();
        QVERIFY(field);
        field->setText(QStringLiteral("abc"));
        field->setFocus();
        QTest::keyClick(field, Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(field->selectedText(), QStringLiteral("abc"));
        QTest::keyClick(field, Qt::Key_X, Qt::ControlModifier);
        QCOMPARE(field->text(), QString());
        QTest::keyClick(field, Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(m_window->editorTabs()->count(), 1);
        QCOMPARE(editor->text(), QStringLiteral("intact"));

        click(AppBar::App::Code);
        for (const char *id : {"core:save", "core:undo", "core:close", "editor:delete-line", "terminal:toggle"})
            QVERIFY2(enabled(id), id);
        QVERIFY(!enabled("notebook:table"));
        editor->setModified(false);
    }

    void reglages()
    {
        const QString path = m_window->config()->path();
        click(AppBar::App::Mail);
        Q_EMIT m_window->mailSpace()->settingsRequested(QStringLiteral("mail"));
        QVERIFY(m_window->inCode());
        EditorTab *editor = m_window->editorTabs()->currentEditor();
        QVERIFY(editor);
        QCOMPARE(editor->filePath(), EditorTab::normalizedPath(path));
        int line = 0, column = 0;
        editor->getCursorPosition(&line, &column);
        QVERIFY(editor->text(line).contains(QStringLiteral("\"mail\"")));
        QVERIFY(editor->text().contains(QStringLiteral("// mes réglages")));   // le reste est gardé
        QVERIFY(!(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther)));
        // Déjà là : pas ajoutée deux fois.
        QVERIFY(m_window->config()->ensureSection(QStringLiteral("mail")));
        QCOMPARE(editor->text().count(QStringLiteral("\"mail\": {")), 1);
        QVERIFY(m_window->config()->ensureSection(QStringLiteral("servers")));
        QVERIFY(m_window->config()->load());
        QVERIFY2(m_window->config()->warnings().isEmpty(), qPrintable(m_window->config()->warnings().join(QLatin1Char(';'))));
    }

    void barreMasquee()
    {
        QVERIFY(m_window->commands()->run(QStringLiteral("app-bar:toggle")));
        QVERIFY(m_window->appBar()->isHidden());
        QVERIFY(m_window->commands()->run(QStringLiteral("app:transfer")));
        QVERIFY(m_window->activeApp());
    }
};

QTEST_MAIN(TestAppBar)
#include "tst_appbar.moc"
