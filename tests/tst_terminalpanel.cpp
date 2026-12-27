// Tests du terminal intégré : créé au premier usage seulement, shell lancé dans le dossier
// du projet, panneau caché et shell relancé après exit, touches laissées au shell
// (ctrl-w, ctrl-p…) ou à la fenêtre (ctrl-shift-*, alt-`), réglages de config.json,
// place à droite des éditeurs, exécution du script courant (ctrl-shift-r).

#include "app/CommandRegistry.h"
#include "app/KeymapManager.h"
#include "app/MainWindow.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "terminal/TerminalPanel.h"
#include "ui/MarkdownView.h"
#include "ui/RoundedPanel.h"

#include <qtermwidget.h>

#include <QAction>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QKeyEvent>
#include <QApplication>
#include <QSignalSpy>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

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
        QCOMPARE(keys, QList<QKeySequence>{QKeySequence(Qt::ControlModifier | Qt::ShiftModifier | Qt::Key_T)});
        QCOMPARE(window.keymap()->shortcuts(QStringLiteral("app:code")),
                 QList<QKeySequence>{QKeySequence(Qt::ControlModifier | Qt::ShiftModifier | Qt::Key_I)});
        for (const QKeySequence &gone : {QKeySequence(Qt::ControlModifier | Qt::Key_QuoteLeft),
                                         QKeySequence(Qt::ControlModifier | Qt::Key_twosuperior),
                                         QKeySequence(Qt::AltModifier | Qt::ShiftModifier | Qt::Key_C)})
            QVERIFY(!window.keymap()->allShortcuts().contains(gone));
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

    // Tué ou en échec : la fin est annoncée une fois, sans boîte de dialogue (QTermWidget 2.5).
    void finBrutale()
    {
        QTemporaryDir tmp;
        TerminalPanel panel;
        panel.show();
        QSignalSpy finished(&panel, &TerminalPanel::shellFinished);
        const QString shell = QStringLiteral("/bin/sh");
        for (const char *command : {"kill -9 $$", "exit 3", "exit 0"}) {
            finished.clear();
            panel.startProgram(tmp.path(), shell, {QStringLiteral("-c"), QLatin1String(command)});
            QTRY_VERIFY2(!panel.isRunning(), command);
            QVERIFY(!QApplication::activeModalWidget());
            QTest::qWait(400);   // deux voies annoncent la fin : une seule compte
            QCOMPARE(finished.count(), 1);
        }
        finished.clear();
        TerminalSettings settings;
        settings.shell = shell;
        panel.applySettings(settings, EditorSettings(), Theme::dark());
        panel.start(tmp.path());
        QVERIFY(panel.isRunning());
        QVERIFY(panel.run(QStringLiteral("kill -9 $$")));
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(!panel.isRunning() && !QApplication::activeModalWidget());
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

        // Vraie frappe ctrl-shift-t depuis l'éditeur : terminal montré, focus dedans. ctrl-` : rien.
        QTest::keyClick(editor, Qt::Key_QuoteLeft, Qt::ControlModifier);
        QVERIFY(!window.terminalPanel());
        QTest::keyClick(editor, Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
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

        // Depuis le terminal : ctrl-` va au shell, ctrl-shift-t le cache et rend le curseur.
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_QuoteLeft, Qt::ControlModifier);
        QVERIFY(panel->isVisible());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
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

    // Page de droite comme les autres : une seule visible, le shell continue caché.
    void aDroiteDesOnglets()
    {
        QTemporaryDir project;
        writeFile(project.filePath(QStringLiteral("a.md")), "# Titre\n");
        MainWindow window(configPath());
        window.resize(1400, 800);
        window.openProject(project.path());
        window.openFile(project.filePath(QStringLiteral("a.md")));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.commands()->run(QStringLiteral("markdown-preview:toggle"));
        auto *markdown = window.findChild<MarkdownView *>();
        QVERIFY(markdown && markdown->isVisible());

        window.commands()->run(QStringLiteral("terminal:toggle"));
        TerminalPanel *panel = window.terminalPanel();
        QVERIFY(panel->isVisible());
        QVERIFY(!markdown->isVisible());
        auto *splitter = qobject_cast<QSplitter *>(panel->parentWidget());
        QVERIFY(splitter);
        QCOMPARE(splitter->orientation(), Qt::Horizontal);
        QVERIFY(panel->x() >= window.editorTabs()->geometry().right());
        QVERIFY(panel->width() > 300);
        // Coins arrondis : au-dessus du terminal, y compris d'un shell relancé.
        auto cornerOnTop = [panel] {
            // children() suit l'ordre d'empilement, du dessous au dessus.
            const QObjectList children = panel->children();
            const auto corners = panel->findChildren<RoundedPanel *>(Qt::FindDirectChildrenOnly);
            return corners.size() == 4 && std::all_of(corners.begin(), corners.end(), [&](RoundedPanel *corner) {
                return children.indexOf(corner) > children.indexOf(panel->terminal());
            });
        };
        QVERIFY(cornerOnTop());
        panel->terminal()->sendText(QStringLiteral("exit\n"));
        QTRY_VERIFY(!panel->isRunning());
        window.commands()->run(QStringLiteral("terminal:toggle"));
        QVERIFY(panel->isRunning());
        QVERIFY(cornerOnTop());

        // Largeur choisie à la souris : gardée quand on y revient par alt-`.
        QList<int> sizes = splitter->sizes();
        const int index = splitter->indexOf(panel);
        sizes[0] -= 100;
        sizes[index] += 100;
        splitter->setSizes(sizes);
        const int width = panel->width();
        window.editorTabs()->currentEditor()->setFocus();
        window.commands()->run(QStringLiteral("terminal:focus"));
        QCOMPARE(panel->width(), width);

        window.commands()->run(QStringLiteral("markdown-preview:toggle"));
        QVERIFY(markdown->isVisible());
        QVERIFY(!panel->isVisible());
        QVERIFY(shellRuns(panel, project.path(), QStringLiteral("a.txt")));
    }

    // QTermWidget coupe les lignes quand il rétrécit : une bascule ne doit pas le retailler.
    void basculeSansPerte()
    {
        QTemporaryDir project;
        writeFile(project.filePath(QStringLiteral("a.md")), "# Titre\n");
        MainWindow window(configPath());
        window.resize(1400, 800);
        window.openProject(project.path());
        window.openFile(project.filePath(QStringLiteral("a.md")));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.commands()->run(QStringLiteral("terminal:toggle"));
        TerminalPanel *panel = window.terminalPanel();
        QTermWidget *term = panel->terminal();
        // Plus large que par défaut : la largeur aussi doit revenir.
        auto *splitter = qobject_cast<QSplitter *>(panel->parentWidget());
        QVERIFY(splitter);
        QList<int> sizes = splitter->sizes();
        sizes[0] -= 100;
        sizes[splitter->indexOf(panel)] += 100;
        splitter->setSizes(sizes);
        QTRY_COMPARE(term->width(), panel->width());
        const QSize size = term->size();

        auto text = [term] {
            QBuffer buffer;
            buffer.open(QIODevice::ReadWrite);
            term->saveHistory(&buffer);
            return buffer.data();
        };
        term->sendText(QStringLiteral("for i in $(seq 1 100); do echo $i-%1; done; echo fi''ni\n")
                           .arg(QString(120, QLatin1Char('x'))));
        QTRY_VERIFY(text().contains("fini"));
        QTest::qWait(200);
        const QByteArray before = text();

        for (int i = 0; i < 2; ++i) {   // la première fois crée l'aperçu
            window.commands()->run(QStringLiteral("markdown-preview:toggle"));
            QTest::qWait(50);
            QVERIFY(!panel->isVisible());
            QCOMPARE(term->size(), size);
            window.commands()->run(QStringLiteral("terminal:toggle"));
            QTest::qWait(50);
            QVERIFY(panel->isVisible());
            QCOMPARE(term->size(), size);
            QCOMPARE(text(), before);
        }
        window.commands()->run(QStringLiteral("terminal:toggle"));
        window.commands()->run(QStringLiteral("terminal:toggle"));
        QTest::qWait(50);
        QCOMPARE(term->size(), size);
        QCOMPARE(text(), before);
    }

    void executeLeScript()
    {
        QTemporaryDir project;
        QVERIFY(QDir(project.path()).mkdir(QStringLiteral("l'été")));
        const QString dir = project.filePath(QStringLiteral("l'été"));
        const QString script = dir + QStringLiteral("/un script.sh");
        const QString out = dir + QStringLiteral("/sortie");
        writeFile(script, "pwd > sortie\n");
        MainWindow window(configPath());
        window.openProject(project.path());
        window.openFile(script);
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        EditorTab *editor = window.editorTabs()->currentEditor();
        QCOMPARE(editor->language(), QStringLiteral("bash"));
        editor->setFocus();
        QTRY_VERIFY(editor->hasFocus());

        // Vraie frappe, texte modifié, terminal pas encore créé.
        editor->append(QStringLiteral("echo un >> sortie\n"));
        QVERIFY(editor->isModified());
        QTest::keyClick(editor, Qt::Key_R, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(!editor->isModified());
        const QByteArray here = QFileInfo(dir).canonicalFilePath().toUtf8();
        QTRY_COMPARE(readFile(out), here + "\nun\n");
        TerminalPanel *panel = window.terminalPanel();
        QVERIFY(panel && panel->isVisible());
        QTRY_VERIFY(panel->hasTerminalFocus());

        // Le shell n'a pas changé de dossier.
        QVERIFY(shellRuns(panel, project.path(), QStringLiteral("a.txt")));

        // Relance depuis le terminal, malgré une saisie commencée.
        QVERIFY(QFile::remove(out));
        panel->terminal()->sendText(QStringLiteral("saisie en cours"));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_R, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_COMPARE(readFile(out), here + "\nun\n");

        // Terminal occupé : rien n'est envoyé.
        QTermWidget *term = panel->terminal();
        QTRY_VERIFY(term->getForegroundProcessId() == term->getShellPID());
        QVERIFY(QFile::remove(out));
        term->sendText(QStringLiteral("sleep 1\n"));
        QTRY_VERIFY(term->getForegroundProcessId() != term->getShellPID());
        window.commands()->run(QStringLiteral("script:run"));
        QTRY_VERIFY(term->getForegroundProcessId() == term->getShellPID());
        QTest::qWait(300);
        QVERIFY(!QFile::exists(out));
    }

    void scriptNonLance()
    {
        QTemporaryDir project;
        const QString text = project.filePath(QStringLiteral("a.txt"));
        writeFile(text, "texte\n");
        MainWindow window(configPath());
        window.commands()->run(QStringLiteral("script:run"));   // aucun onglet
        QVERIFY(!window.terminalPanel());

        window.openFile(text);
        window.editorTabs()->currentEditor()->append(QStringLiteral("suite"));
        window.commands()->run(QStringLiteral("script:run"));
        QVERIFY(!window.terminalPanel());
        QCOMPARE(readFile(text), QByteArray("texte\n"));   // pas enregistré non plus

        // Sans titre : nom demandé, annulé.
        int asked = 0;
        window.editorTabs()->setPathAsker([&asked](EditorTab *) {
            ++asked;
            return QString();
        });
        window.editorTabs()->newFile()->forceLanguage(QStringLiteral("python"));
        window.commands()->run(QStringLiteral("script:run"));
        QCOMPARE(asked, 1);
        QVERIFY(!window.terminalPanel());
    }

    // Un nom de dossier ne doit pas pouvoir taper une commande.
    void caractereDeControleRefuse()
    {
        QTemporaryDir project;
        MainWindow window(configPath());
        window.openProject(project.path());
        window.commands()->run(QStringLiteral("terminal:toggle"));
        TerminalPanel *panel = window.terminalPanel();
        QVERIFY(shellRuns(panel, project.path(), QStringLiteral("a.txt")));
        QTermWidget *term = panel->terminal();
        QTRY_VERIFY(term->getForegroundProcessId() == term->getShellPID());
        QVERIFY(!panel->changeDir(QStringLiteral("/tmp/a\x03touch b\n")));
        QVERIFY(!panel->run(QStringLiteral("echo a\necho b")));
        QVERIFY(panel->changeDir(project.path()));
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
