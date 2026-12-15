// Tests du terminal intégré : créé au premier ctrl-` seulement, shell lancé dans le dossier
// du projet, panneau caché et shell relancé après exit, touches laissées au shell
// (ctrl-w, ctrl-p…) ou à la fenêtre (ctrl-shift-*, ctrl-`), réglages de config.json.

#include "app/CommandRegistry.h"
#include "app/KeymapManager.h"
#include "app/MainWindow.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "terminal/TerminalPanel.h"

#include <qtermwidget.h>

#include <QAction>
#include <QFile>
#include <QFileInfo>
#include <QKeyEvent>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

void writeFile(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

bool goesToShell(Qt::Key key, Qt::KeyboardModifiers mods, const QList<QKeySequence> &reserved = {})
{
    const QKeyEvent event(QEvent::ShortcutOverride, key, mods);
    return TerminalPanel::keyGoesToShell(&event, reserved);
}

} // namespace

class TestTerminalPanel : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_config;
    QTemporaryDir m_cache;   // schémas de couleurs générés, hors du vrai ~/.cache

    // config.json avec /bin/sh : invite et démarrage prévisibles.
    QString configPath()
    {
        const QString path = m_config.filePath(QStringLiteral("config.json"));
        if (!QFile::exists(path))
            writeFile(path, R"({"terminal": {"shell": "/bin/sh"}})");
        return path;
    }

    // Un fichier écrit par le shell : il a bien démarré et lit ce qu'on lui envoie.
    static bool shellRuns(TerminalPanel *panel, const QString &dir, const QString &name)
    {
        panel->terminal()->sendText(QStringLiteral("pwd > %1\n").arg(name));
        const QString path = dir + QLatin1Char('/') + name;
        if (!QTest::qWaitFor([&] { return readFile(path).endsWith('\n'); }, 5000))
            return false;
        return true;
    }

private Q_SLOTS:
    void initTestCase()
    {
        qputenv("XDG_CACHE_HOME", m_cache.path().toUtf8());
    }

    void rienAuDemarrage()
    {
        MainWindow window(configPath());
        QVERIFY(!window.terminalPanel());
        QVERIFY(window.findChildren<QTermWidget *>().isEmpty());
        QVERIFY(window.commands()->action(QStringLiteral("terminal:toggle")));
        QVERIFY(window.commands()->action(QStringLiteral("terminal:focus")));
    }

    void raccourcisParDefaut()
    {
        MainWindow window(configPath());
        const QList<QKeySequence> keys = window.keymap()->shortcuts(QStringLiteral("terminal:toggle"));
        QCOMPARE(keys.value(0), QKeySequence(Qt::ControlModifier | Qt::ShiftModifier | Qt::Key_T));
        QVERIFY(keys.contains(QKeySequence(Qt::ControlModifier | Qt::Key_QuoteLeft)));
        // Même touche physique en AZERTY.
        QVERIFY(keys.contains(QKeySequence(Qt::ControlModifier | Qt::Key_twosuperior)));
    }

    // Le fond du terminal est celui de l'éditeur, et suit un changement de thème.
    void couleursDuTheme()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("config.json"));
        writeFile(path, R"({"theme": "dracula", "terminal": {"shell": "/bin/sh"}})");
        MainWindow window(path);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.commands()->action(QStringLiteral("terminal:toggle"))->trigger();
        TerminalPanel *panel = window.terminalPanel();
        QVERIFY(panel && panel->isRunning());

        auto corner = [panel] {
            const QImage image = panel->terminal()->grab().toImage();
            return image.pixelColor(image.width() / 2, image.height() - 5);   // bas, hors barre de défilement
        };
        QTRY_COMPARE(corner(), Theme::byName(QStringLiteral("dracula")).panelBackground);
        const Theme nord = Theme::byName(QStringLiteral("nord"));
        panel->applySettings(TerminalSettings{}, EditorSettings{}, nord);
        QTRY_COMPARE(corner(), nord.panelBackground);
    }

    void shellDansLeProjetPuisExit()
    {
        QTemporaryDir project;
        MainWindow window(configPath());
        window.openProject(project.path());
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));

        window.commands()->action(QStringLiteral("terminal:toggle"))->trigger();
        TerminalPanel *panel = window.terminalPanel();
        QVERIFY(panel);
        QVERIFY(panel->isVisible());
        QVERIFY(panel->isRunning());
        QTRY_VERIFY(panel->hasTerminalFocus());
        QVERIFY(shellRuns(panel, project.path(), QStringLiteral("a.txt")));
        QCOMPARE(readFile(project.filePath(QStringLiteral("a.txt"))).trimmed(),
                 QFileInfo(project.path()).canonicalFilePath().toUtf8());

        // exit : panneau caché, terminal jeté ; ctrl-` relance un shell neuf.
        QSignalSpy finished(panel, &TerminalPanel::shellFinished);
        panel->terminal()->sendText(QStringLiteral("exit\n"));
        QVERIFY(finished.wait(5000));
        QVERIFY(!panel->isRunning());
        QVERIFY(!panel->isVisible());
        QTRY_VERIFY(window.findChildren<QTermWidget *>().isEmpty());

        window.commands()->action(QStringLiteral("terminal:toggle"))->trigger();
        QVERIFY(panel->isRunning());
        QVERIFY(panel->isVisible());
        QVERIFY(shellRuns(panel, project.path(), QStringLiteral("b.txt")));
    }

    void suitLeDossierOuvert()
    {
        QTemporaryDir first;
        QTemporaryDir second;
        QTemporaryDir third;
        MainWindow window(configPath());
        window.openProject(first.path());
        window.commands()->action(QStringLiteral("terminal:toggle"))->trigger();
        TerminalPanel *panel = window.terminalPanel();
        QVERIFY(shellRuns(panel, first.path(), QStringLiteral("a.txt")));

        // Shell à l'invite (même caché) : il suit le nouveau dossier.
        window.commands()->action(QStringLiteral("terminal:toggle"))->trigger();
        QVERIFY(!panel->isVisible());
        window.openProject(second.path());
        QVERIFY(shellRuns(panel, second.path(), QStringLiteral("b.txt")));
        QCOMPARE(readFile(second.filePath(QStringLiteral("b.txt"))).trimmed(),
                 QFileInfo(second.path()).canonicalFilePath().toUtf8());

        // Commande au premier plan : rien n'est envoyé.
        QTermWidget *term = panel->terminal();
        term->sendText(QStringLiteral("sleep 2\n"));
        QVERIFY(QTest::qWaitFor([&] { return term->getForegroundProcessId() != term->getShellPID(); }, 3000));
        QVERIFY(!panel->changeDir(third.path()));
    }

    void apostrophesDansLeChemin()
    {
        QCOMPARE(TerminalPanel::shellQuote(QStringLiteral("/a b/l'été")), QStringLiteral("'/a b/l'\\''été'"));
    }

    void basculeEtFocus()
    {
        QTemporaryDir project;
        writeFile(project.filePath(QStringLiteral("f.txt")), "texte\n");
        MainWindow window(configPath());
        window.openProject(project.path());
        window.openFile(project.filePath(QStringLiteral("f.txt")));
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        EditorTab *editor = window.editorTabs()->currentEditor();
        editor->setFocus();
        QTRY_VERIFY(editor->hasFocus());

        // Vraie frappe ctrl-` depuis l'éditeur : terminal montré, focus dedans.
        QTest::keyClick(editor, Qt::Key_QuoteLeft, Qt::ControlModifier);
        TerminalPanel *panel = window.terminalPanel();
        QVERIFY(panel);
        QVERIFY(panel->isVisible());
        QTRY_VERIFY(panel->hasTerminalFocus());

        // alt-` : retour à l'éditeur, terminal toujours visible ; encore : au terminal.
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_QuoteLeft, Qt::AltModifier);
        QTRY_VERIFY(editor->hasFocus());
        QVERIFY(panel->isVisible());
        window.commands()->action(QStringLiteral("terminal:focus"))->trigger();
        QTRY_VERIFY(panel->hasTerminalFocus());

        // ctrl-w dans le terminal va au shell : l'onglet reste ouvert.
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_W, Qt::ControlModifier);
        QCOMPARE(window.editorTabs()->count(), 1);

        // ctrl-` depuis le terminal (touche réservée) : caché, focus rendu à l'éditeur.
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_QuoteLeft, Qt::ControlModifier);
        QVERIFY(!panel->isVisible());
        QTRY_VERIFY(editor->hasFocus());
        QVERIFY(panel->isRunning());   // le shell continue, caché

        // ctrl-shift-t : ouvre depuis l'éditeur, ferme depuis le terminal.
        QTest::keyClick(editor, Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(panel->isVisible());
        QTRY_VERIFY(panel->hasTerminalFocus());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(!panel->isVisible());
        QTRY_VERIFY(editor->hasFocus());

        // Terminal visible mais focus dans l'éditeur : ctrl-shift-t le ferme aussi.
        QTest::keyClick(editor, Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(panel->hasTerminalFocus());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_QuoteLeft, Qt::AltModifier);
        QTRY_VERIFY(editor->hasFocus());
        QVERIFY(panel->isVisible());
        QTest::keyClick(editor, Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(!panel->isVisible());
        QVERIFY(editor->hasFocus());
    }

    void touchesDuShell()
    {
        const QList<QKeySequence> reserved = {QKeySequence(Qt::ControlModifier | Qt::Key_QuoteLeft)};
        QVERIFY(goesToShell(Qt::Key_C, Qt::ControlModifier));
        QVERIFY(goesToShell(Qt::Key_W, Qt::ControlModifier));
        QVERIFY(goesToShell(Qt::Key_P, Qt::ControlModifier));
        QVERIFY(goesToShell(Qt::Key_Escape, Qt::NoModifier));
        QVERIFY(goesToShell(Qt::Key_Tab, Qt::NoModifier));
        QVERIFY(goesToShell(Qt::Key_Up, Qt::AltModifier));
        QVERIFY(goesToShell(Qt::Key_A, Qt::ShiftModifier));
        QVERIFY(!goesToShell(Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier));
        QVERIFY(!goesToShell(Qt::Key_F, Qt::ControlModifier | Qt::ShiftModifier));
        QVERIFY(!goesToShell(Qt::Key_QuoteLeft, Qt::ControlModifier, reserved));
    }

    void reglages()
    {
        const EditorSettings editor;
        TerminalSettings t;
        // Vide : fichier assorti au thème, dans le cache (XDG_CACHE_HOME du test).
        const QString dracula = TerminalPanel::colorScheme(t, Theme::byName(QStringLiteral("dracula")));
        QCOMPARE(dracula, m_cache.filePath(QStringLiteral("inkwell/terminal/dracula.colorscheme")));
        QCOMPARE(readFile(dracula), TerminalColorScheme::content(Theme::byName(QStringLiteral("dracula"))));
        // Dossier impossible à créer : schéma intégré selon sombre / clair.
        const QString blocked = m_cache.filePath(QStringLiteral("fichier"));
        writeFile(blocked, "x");
        QCOMPARE(TerminalPanel::colorScheme(t, Theme::dark(), blocked + QStringLiteral("/sous")),
                 QStringLiteral("DarkPastels"));
        QCOMPARE(TerminalPanel::colorScheme(t, Theme::light(), blocked + QStringLiteral("/sous")),
                 QStringLiteral("BlackOnWhite"));
        QVERIFY(QTermWidget::availableColorSchemes().contains(QStringLiteral("DarkPastels")));
        QVERIFY(QTermWidget::availableColorSchemes().contains(QStringLiteral("BlackOnWhite")));
        // Réglage : prioritaire sur le thème.
        t.colorScheme = QStringLiteral("Solarized");
        QCOMPARE(TerminalPanel::colorScheme(t, Theme::dark()), QStringLiteral("Solarized"));

        QCOMPARE(TerminalPanel::font(t, editor).pointSize(), editor.fontSize);
        t.fontSize = 14;
        t.fontFamily = QStringLiteral("DejaVu Sans Mono");
        QCOMPARE(TerminalPanel::font(t, editor).pointSize(), 14);
        QCOMPARE(TerminalPanel::font(t, editor).family(), QStringLiteral("DejaVu Sans Mono"));

        t.shell = QStringLiteral("/bin/zsh");
        QCOMPARE(TerminalPanel::shellProgram(t), QStringLiteral("/bin/zsh"));
        t.shell.clear();
        qputenv("SHELL", "/bin/dash");
        QCOMPARE(TerminalPanel::shellProgram(t), QStringLiteral("/bin/dash"));
        qunsetenv("SHELL");
        QCOMPARE(TerminalPanel::shellProgram(t), QStringLiteral("/bin/bash"));
    }

    void sectionTerminalDeLaConfig()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        Config config(path);
        QVERIFY(config.load());
        QCOMPARE(config.terminal(), TerminalSettings());

        writeFile(path, R"({"terminal": {"shell": "/bin/zsh", "fontFamily": "Hack",
                           "fontSize": 13, "colorScheme": "Tango"}})");
        QVERIFY(config.load());
        QVERIFY(config.warnings().isEmpty());
        QCOMPARE(config.terminal().shell, QStringLiteral("/bin/zsh"));
        QCOMPARE(config.terminal().fontFamily, QStringLiteral("Hack"));
        QCOMPARE(config.terminal().fontSize, 13);
        QCOMPARE(config.terminal().colorScheme, QStringLiteral("Tango"));

        // Mauvais types ou bornes : défaut de la clé, avertissement.
        writeFile(path, R"({"terminal": {"shell": 3, "fontSize": 4}})");
        QVERIFY(config.load());
        QCOMPARE(config.warnings().size(), 2);
        QCOMPARE(config.terminal(), TerminalSettings());
        writeFile(path, R"({"terminal": {"fontSize": 99}})");
        QVERIFY(config.load());
        QCOMPARE(config.warnings().size(), 1);
        writeFile(path, R"({"terminal": []})");
        QVERIFY(config.load());
        QCOMPARE(config.warnings().size(), 1);
    }
};

QTEST_MAIN(TestTerminalPanel)
#include "tst_terminalpanel.moc"
