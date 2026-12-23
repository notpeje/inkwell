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
#include "ui/EditorStatus.h"
#include "ui/MenuButton.h"

#include <QAction>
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
