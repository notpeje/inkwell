// Page « Agent » du code : agents proposés, présélection, lancement à la racine du projet, arrêt,
// exécution partagée avec l'appli « Agents », raccourcis depuis les terminaux.

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "opencode/AgentPage.h"
#include "opencode/AgentPanel.h"
#include "opencode/AgentRuns.h"
#include "opencode/AgentSpace.h"
#include "opencode/AgentTerminals.h"
#include "opencode/AgentTree.h"
#include "terminal/TerminalPanel.h"
#include "ui/AppBar.h"
#include "ui/AppButton.h"
#include "ui/GitChangesView.h"
#include "ui/GitGraphView.h"
#include "ui/MarkdownView.h"

#include <qtermwidget.h>

#include <QApplication>
#include <QBuffer>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QPushButton>
#include <QSignalSpy>
#include <QSplitter>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <memory>

using State = AgentRuns::State;

namespace {

const QByteArray Chief = "---\npermissions:\n  - {action: subagent, resource: aide, effect: allow}\n---\n";
constexpr auto AltShift = Qt::AltModifier | Qt::ShiftModifier;
constexpr auto CtrlShift = Qt::ControlModifier | Qt::ShiftModifier;

} // namespace

class TestAgentPage : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;

    QString path(const QString &name) const { return m_tmp->filePath(name); }
    QString write(const QString &name, const QByteArray &text)
    {
        const QString file = path(name);
        QDir().mkpath(QFileInfo(file).path());
        QFile f(file);
        return f.open(QIODevice::WriteOnly) && f.write(text) == text.size() ? file : QString();
    }
    QByteArray read(const QString &name) const
    {
        QFile f(path(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    QString global(const QString &name, const QByteArray &text)
    {
        return write(QStringLiteral("xdg/opencode/agents/%1.md").arg(name), text);
    }
    QString local(const QString &name, const QByteArray &text)
    {
        return write(QStringLiteral("projet/.opencode/agents/%1.md").arg(name), text);
    }
    QString globalDir() const { return path(QStringLiteral("xdg/opencode")); }
    QString project() const { return path(QStringLiteral("projet")); }
    // Note ses arguments et son dossier dans le dossier de travail, puis attend « fin ».
    QString fakeProgram()
    {
        const QString program = write(QStringLiteral("bin/opencode"),
                                      "#!/bin/sh\nprintf '%s\\n' \"$PWD\" \"$@\" > trace.tmp\nmv trace.tmp trace\necho bonjour\n"
                                      "n=0\nwhile [ ! -e fin ] && [ $n -lt 600 ]; do sleep 0.05; n=$((n+1)); done\n");
        QFile::setPermissions(program, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return program;
    }
    static QStringList names(const QList<AgentCatalog::Entry> &entries)
    {
        QStringList list;
        for (const AgentCatalog::Entry &entry : entries)
            list << entry.name;
        return list;
    }
    static QByteArray output(TerminalPanel *terminal)
    {
        QBuffer text;
        text.open(QIODevice::ReadWrite);
        terminal->terminal()->saveHistory(&text);
        return text.data();
    }

    // Fenêtre sur le projet, fichier note.md ouvert, curseur dedans.
    std::unique_ptr<MainWindow> openWindow(const QByteArray &opencode = {})
    {
        write(QStringLiteral("projet/note.md"), "texte\n");
        write(QStringLiteral("projet/autre.md"), "x\n");
        const QString config = write(QStringLiteral("config.json"),
                                     "{ \"terminal\": { \"shell\": \"/bin/sh\" }, \"opencode\": { \"program\": \""
                                         + fakeProgram().toUtf8() + "\"" + opencode + " } }");
        auto window = std::make_unique<MainWindow>(config);
        window->openProject(project());
        window->openFile(path(QStringLiteral("projet/note.md")));
        window->show();
        window->activateWindow();
        if (!QTest::qWaitForWindowActive(window.get()))
            return {};
        window->editorTabs()->currentEditor()->setFocus();
        return window;
    }
    static void key(Qt::Key k, Qt::KeyboardModifiers mods) { QTest::keyClick(QApplication::focusWidget(), k, mods); }

private Q_SLOTS:
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        QVERIFY(m_tmp->isValid());
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(path(QStringLiteral("xdg"))));
        qputenv("XDG_CACHE_HOME", QFile::encodeName(path(QStringLiteral("cache"))));
        QDir().mkpath(project());
    }
    void cleanup() { m_tmp.reset(); }

    void agentsProposes()
    {
        const QStringList here = {project()};
        QVERIFY(AgentPage::offered({}, globalDir(), {}).isEmpty());
        QVERIFY(AgentPage::offered(project(), globalDir(), {}).isEmpty());
        local(QStringLiteral("local"), "x");
        local(QStringLiteral("aide"), "---\nmode: subagent\n---\n");
        local(QStringLiteral("eteint"), "---\ndisable: true\n---\n");
        local(QStringLiteral("double"), "x");
        global(QStringLiteral("absent"), "x");
        global(QStringLiteral("ailleurs"), "x");
        global(QStringLiteral("audit"), "x");
        global(QStringLiteral("chef"), Chief);
        global(QStringLiteral("double"), "x");
        global(QStringLiteral("eteint"), "x");   // celui du projet, désactivé, l'emporte quand même
        QFile::link(project(), path(QStringLiteral("lien")));
        const QMap<QString, QStringList> folders = {
            {QStringLiteral("ailleurs"), {m_tmp->path()}}, {QStringLiteral("audit"), {m_tmp->path(), path(QStringLiteral("lien"))}},
            {QStringLiteral("chef"), here},                {QStringLiteral("double"), here},
            {QStringLiteral("eteint"), here}};
        const QList<AgentCatalog::Entry> agents = AgentPage::offered(project(), globalDir(), folders);
        QCOMPARE(names(agents), (QStringList{"chef", "double", "local", "audit"}));
        QCOMPARE(agents.at(1).project, project());
    }

    void sansProjetNiAgent()
    {
        QWidget window;
        AgentRuns runs(&window);
        AgentPage page(&runs, globalDir());
        page.show();
        QVERIFY(page.note()->isVisible() && !page.taskField()->isVisible() && !page.link()->isVisible());
        const QString noProject = page.note()->text();
        page.setProject(project());
        QVERIFY(page.note()->isVisible() && page.note()->text() != noProject);
        QVERIFY(!page.runButton()->isVisible() && !page.agents()->isVisible());
        QSignalSpy asked(&page, &AgentPage::agentsRequested);
        Q_EMIT page.link()->linkActivated(QString());
        QCOMPARE(asked.size(), 1);
        QVERIFY(asked.first().first().toString().isEmpty());

        // Un agent apparaît dans le projet : proposé sans rien faire.
        local(QStringLiteral("neuf"), "x");
        QTRY_VERIFY(page.taskField()->isVisible());
        QVERIFY(!page.note()->isVisible());
        page.setProject({});
        QCOMPARE(page.note()->text(), noProject);
    }

    void reglesRelues()
    {
        const QString file = local(QStringLiteral("a"), "---\npermissions:\n  - {action: external_directory, effect: deny}\n---\n");
        QWidget window;
        AgentRuns runs(&window);
        AgentPage page(&runs, globalDir());
        page.setProject(project());
        QCOMPARE(page.agents()->count(), 0);   // cachée : rien n'est lu
        page.show();
        QCOMPARE(page.agents()->count(), 1);
        QVERIFY(page.rules()->text().contains(QStringLiteral("external_directory")));
        QTest::qWait(50);
        local(QStringLiteral("a"), "ouvert");
        QTRY_VERIFY(page.rules()->text().contains(QStringLiteral("hors du dossier")));
        QSignalSpy asked(&page, &AgentPage::agentsRequested);
        Q_EMIT page.link()->linkActivated(QString());
        QCOMPARE(asked.value(0).value(0).toString(), file);
    }

    void lancerPreselectionnerArreter()
    {
        local(QStringLiteral("a"), "x");
        const QString second = local(QStringLiteral("b"), "x");
        QWidget window;
        AgentRuns runs(&window);
        runs.setProgram(fakeProgram());
        AgentPage page(&runs, globalDir());
        QSignalSpy messages(&page, &AgentPage::message);
        page.setProject(project());
        page.show();
        QCOMPARE(page.agents()->currentText(), QStringLiteral("a"));
        QCOMPARE(runs.runningCount(), 0);

        page.agents()->setCurrentIndex(1);
        page.taskField()->setText(QStringLiteral("  $(touch pirate) --auto "));
        QTest::keyClick(page.taskField(), Qt::Key_Return);
        QCOMPARE(runs.state(second, project()), State::Running);
        QTRY_VERIFY(QFile::exists(path(QStringLiteral("projet/trace"))));
        QCOMPARE(QString::fromUtf8(read(QStringLiteral("projet/trace"))).split(u'\n', Qt::SkipEmptyParts),
                 (QStringList{QFileInfo(project()).canonicalFilePath(), "run", "--standalone", "--agent=b", "--",
                              "$(touch pirate) --auto"}));
        QTRY_COMPARE(page.runButton()->text(), QStringLiteral("Arrêter"));
        QVERIFY(messages.isEmpty());

        // Dossier occupé : dit, rien de plus n'est lancé.
        page.agents()->setCurrentIndex(0);
        QCOMPARE(page.runButton()->text(), QStringLiteral("Lancer"));
        QTest::mouseClick(page.runButton(), Qt::LeftButton);
        QCOMPARE(messages.size(), 1);
        QCOMPARE(runs.runningCount(), 1);

        // Autre projet : l'agent continue ; au retour, le dernier lancé est choisi.
        const QString other = path(QStringLiteral("autre"));
        QDir().mkpath(other);
        page.setProject(other);
        QVERIFY(page.note()->isVisible());
        QCOMPARE(runs.runningCount(), 1);
        page.setProject(project());
        QCOMPARE(page.agents()->currentText(), QStringLiteral("b"));
        QCOMPARE(page.terminals()->currentWidget(), runs.terminal(second, project()));

        // Un choix à la main reste quand la page est cachée puis remontrée.
        page.agents()->setCurrentIndex(0);
        page.hide();
        page.show();
        QCOMPARE(page.agents()->currentText(), QStringLiteral("a"));
        page.agents()->setCurrentIndex(1);

        QTest::mouseClick(page.runButton(), Qt::LeftButton);
        QTRY_COMPARE(runs.state(second, project()), State::Done);
        QTRY_COMPARE(page.runButton()->text(), QStringLiteral("Lancer"));
        QVERIFY(output(runs.terminal(second, project())).contains("bonjour"));

        // Le même, relancé de l'appli après un autre choix ici : c'est lui qu'on retrouve.
        page.agents()->setCurrentIndex(0);
        page.hide();
        AgentTerminals app(&runs);
        AgentCatalog::Entry again;
        again.path = second;
        again.name = QStringLiteral("b");
        QCOMPARE(runs.start(again, project(), QStringLiteral("x"), &app), QString());
        page.show();
        QCOMPARE(page.agents()->currentText(), QStringLiteral("b"));
        QCOMPARE(page.runButton()->text(), QStringLiteral("Arrêter"));
        QCOMPARE(page.terminals()->currentWidget(), runs.terminal(second, project()));
    }

    void refus()
    {
        const QString file = local(QStringLiteral("a"), "x");
        QWidget window;
        AgentRuns runs(&window);
        AgentPage page(&runs, globalDir());
        QSignalSpy messages(&page, &AgentPage::message);
        page.setProject(project());
        page.show();
        const auto refused = [&](const QString &text) {
            messages.clear();
            QTest::keyClick(page.taskField(), Qt::Key_Return);
            return messages.size() == 1 && messages.first().first().toString().contains(text) && !runs.terminal(file, project());
        };
        runs.setProgram(path(QStringLiteral("nulle part")));
        QVERIFY(refused(QStringLiteral("opencode")));

        runs.setProgram(fakeProgram());
        AgentTerminals elsewhere(&runs);
        for (int i = 0; i < AgentRuns::MaxRunning; ++i) {
            const QString dir = path(QStringLiteral("d%1").arg(i));
            QDir().mkpath(dir);
            AgentCatalog::Entry agent;
            agent.path = QStringLiteral("/x.md");
            agent.name = QStringLiteral("x");
            QCOMPARE(runs.start(agent, dir, QStringLiteral("x"), &elsewhere), QString());
        }
        QVERIFY(refused(QString::number(AgentRuns::MaxRunning)));
        runs.stopAll();
        QTRY_COMPARE(runs.runningCount(), 0);

        // Enregistrement refusé : rien ne part. Agent devenu sous-agent pendant ce temps : non plus.
        page.setPrepare([](const QString &, QStringList *) { return false; });
        messages.clear();
        QTest::keyClick(page.taskField(), Qt::Key_Return);
        QVERIFY(messages.isEmpty() && runs.runningCount() == 0);
        page.setPrepare([this](const QString &, QStringList *) {
            local(QStringLiteral("a"), "---\nmode: subagent\n---\n");
            return true;
        });
        QVERIFY(refused(QString()));

        // Projet refusé : le dossier personnel.
        const QByteArray home = qgetenv("HOME");
        qputenv("HOME", QFile::encodeName(project()));
        page.setPrepare({});
        local(QStringLiteral("a"), "x");
        page.reload();
        const bool homeRefused = refused(QStringLiteral("trop large"));
        qputenv("HOME", home);
        QVERIFY(homeRefused);
    }

    void dansLaFenetre()
    {
        const QString file = local(QStringLiteral("a"), "x");
        auto window = openWindow();
        QVERIFY(window);
        QVERIFY(!window->agentPage());   // rien avant le premier usage
        QVERIFY(window->findChildren<AgentRuns *>().isEmpty());
        EditorTab *editor = window->editorTabs()->currentEditor();
        QTRY_VERIFY(editor->hasFocus());
        // Retirés : ni commande, ni caractère écrit dans le fichier.
        key(Qt::Key_C, AltShift);
        key(Qt::Key_QuoteLeft, Qt::ControlModifier);
        QTest::sendKeyEvent(QTest::Click, editor, Qt::Key_twosuperior, QStringLiteral("²"), Qt::ControlModifier);
        QVERIFY(!window->terminalPanel());
        QVERIFY(window->inCode() && editor->hasFocus());
        QVERIFY(!editor->isModified());

        key(Qt::Key_A, AltShift);
        AgentPage *page = window->agentPage();
        QVERIFY(page && page->isVisible());
        QTRY_VERIFY(page->taskField()->hasFocus());
        key(Qt::Key_A, AltShift);
        QVERIFY(!page->isVisible());
        QTRY_VERIFY(editor->hasFocus());

        // Fermée, elle n'arrête rien ; rouverte, sortie complète et même largeur.
        key(Qt::Key_A, AltShift);
        QTRY_VERIFY(page->taskField()->hasFocus());
        QTest::keyClick(page->taskField(), Qt::Key_Return);
        auto *runs = window->findChild<AgentRuns *>();
        QCOMPARE(runs->state(file, project()), State::Running);
        QTRY_VERIFY(output(runs->terminal(file, project())).contains("bonjour"));
        QTest::qWait(50);
        const int width = page->width();
        key(Qt::Key_A, AltShift);
        QTRY_VERIFY(editor->hasFocus());
        QCOMPARE(runs->runningCount(), 1);
        key(Qt::Key_A, AltShift);
        QCOMPARE(page->width(), width);
        QVERIFY(runs->terminal(file, project())->isVisible());
        QVERIFY(output(runs->terminal(file, project())).contains("bonjour"));

        // Dans l'appli : la même, arrêtée de là-bas ; de retour, la sortie est là.
        Q_EMIT page->link()->linkActivated(QString());
        AgentSpace *space = window->agentSpace();
        QVERIFY(space && window->activeApp() == space);
        QCOMPARE(space->panel()->agent()->path, file);
        QCOMPARE(space->runs(), runs);
        QCOMPARE(space->panel()->terminals()->currentWidget(), runs->terminal(file, project()));
        QVERIFY(runs->terminal(file, project())->isVisible());
        QVERIFY(output(runs->terminal(file, project())).contains("bonjour"));
        QTRY_COMPARE(space->panel()->runButton(0)->text(), QStringLiteral("Arrêter"));
        QTest::mouseClick(space->panel()->runButton(0), Qt::LeftButton);
        QTRY_COMPARE(runs->runningCount(), 0);
        QVERIFY(window->statusBar()->currentMessage().startsWith(QStringLiteral("a a terminé")));
        QVERIFY(window->commands()->run(QStringLiteral("app:code")));
        QVERIFY(page->isVisible());
        QCOMPARE(page->terminals()->currentWidget(), runs->terminal(file, project()));
        QCOMPARE(page->runButton()->text(), QStringLiteral("Lancer"));

        // Modifié dans l'appli sans être enregistré : enregistré, puis lancé.
        EditorTab *text = space->tabs()->findEditor(file);
        QVERIFY(text);
        text->append(QStringLiteral("suite\n"));
        QTest::mouseClick(page->runButton(), Qt::LeftButton);
        QCOMPARE(runs->runningCount(), 1);
        QVERIFY(!text->isModified());
        QVERIFY(read(QStringLiteral("projet/.opencode/agents/a.md")).endsWith("suite\n"));

        // Lancé de l'appli : visible ici.
        write(QStringLiteral("projet/fin"), "x");
        QTRY_COMPARE(runs->runningCount(), 0);
        QFile::remove(path(QStringLiteral("projet/fin")));
        QVERIFY(window->commands()->run(QStringLiteral("app:agents")));
        QTRY_COMPARE(space->panel()->runButton(0)->text(), QStringLiteral("Lancer"));
        QTest::mouseClick(space->panel()->runButton(0), Qt::LeftButton);
        QTRY_COMPARE(runs->runningCount(), 1);
        QVERIFY(window->commands()->run(QStringLiteral("app:code")));
        QCOMPARE(page->terminals()->currentWidget(), runs->terminal(file, project()));
        QCOMPARE(page->runButton()->text(), QStringLiteral("Arrêter"));

        // Fermer la fenêtre demande d'abord.
        runs->setConfirm([](const QString &) { return false; });
        QVERIFY(!window->close());
        QCOMPARE(runs->runningCount(), 1);
        runs->setConfirm([](const QString &) { return true; });
        QVERIFY(window->close());
        QTRY_COMPARE(runs->runningCount(), 0);
    }

    // Projet changé avant même d'avoir ouvert l'appli : son agent y est, tant qu'il travaille.
    void ancienProjetDansLAppli()
    {
        const QString file = local(QStringLiteral("a"), "x");
        auto window = openWindow();
        QVERIFY(window);
        QVERIFY(window->commands()->run(QStringLiteral("agent:toggle")));
        AgentPage *page = window->agentPage();
        QTest::mouseClick(page->runButton(), Qt::LeftButton);
        auto *runs = window->findChild<AgentRuns *>();
        QCOMPARE(runs->runningCount(), 1);
        QCOMPARE(window->appBar()->button(AppBar::App::Agents)->badge(), 1);
        const QString other = path(QStringLiteral("autre"));
        QDir().mkpath(other);
        window->openProject(other);
        QVERIFY(page->note()->isVisible());
        QVERIFY(window->commands()->run(QStringLiteral("app:agents")));
        QCOMPARE(names(window->agentSpace()->entries()), QStringList{QStringLiteral("a")});
        Q_EMIT page->agentsRequested(file);
        QVERIFY(runs->terminal(file, project())->isVisible());
        QTest::mouseClick(window->agentSpace()->panel()->runButton(0), Qt::LeftButton);
        QTRY_COMPARE(runs->runningCount(), 0);
    }

    // Les pages de droite s'enchaînent sans souris, depuis chacun des deux terminaux.
    void raccourcisDepuisLesTerminaux()
    {
        for (const QStringList &args : {QStringList{"init", "-q"}, QStringList{"add", "-A"},
                                        QStringList{"-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "--allow-empty", "-m", "x"}}) {
            QProcess git;
            git.start(QStringLiteral("git"), QStringList{QStringLiteral("-C"), project()} + args);
            QVERIFY(git.waitForFinished() && git.exitCode() == 0);
        }
        const QString file = local(QStringLiteral("a"), "x");
        auto window = openWindow();
        QVERIFY(window);
        MainWindow *w = window.get();
        QTRY_VERIFY(w->commands()->run(QStringLiteral("git:changes")) && w->gitChanges());   // dépôt lu
        if (w->gitChanges()->isVisible())
            w->commands()->run(QStringLiteral("git:changes"));

        QVERIFY(w->commands()->run(QStringLiteral("agent:toggle")));
        QTest::mouseClick(w->agentPage()->runButton(), Qt::LeftButton);
        auto *runs = w->findChild<AgentRuns *>();
        QCOMPARE(runs->runningCount(), 1);
        TerminalPanel *agent = runs->terminal(file, project());
        const std::function<void()> toAgent = [&] {
            if (!w->agentPage()->isVisible())
                w->commands()->run(QStringLiteral("agent:toggle"));
            agent->focusTerminal();
            QTRY_VERIFY(agent->hasTerminalFocus());
        };
        const std::function<void()> toShell = [&] {
            if (!w->terminalPanel() || !w->terminalPanel()->isVisible())
                w->commands()->run(QStringLiteral("terminal:toggle"));
            w->terminalPanel()->focusTerminal();
            QTRY_VERIFY(w->terminalPanel()->hasTerminalFocus());
        };
        for (const auto &enter : {toAgent, toShell}) {
            const bool fromAgent = !w->terminalPanel();   // premier tour : le terminal du code n'existe pas
            enter();
            key(Qt::Key_G, AltShift);
            QVERIFY(w->gitChanges()->isVisible() && !w->agentPage()->isVisible());
            enter();
            key(Qt::Key_G, CtrlShift);
            QVERIFY(w->gitGraph() && w->gitGraph()->isVisible());
            enter();
            key(Qt::Key_M, CtrlShift);
            QVERIFY(w->markdownView() && w->markdownView()->isVisible());
            enter();
            key(Qt::Key_A, AltShift);   // ferme la page, ou l'ouvre à la place du terminal
            QCOMPARE(w->agentPage()->isVisible(), !fromAgent);
            enter();
            key(Qt::Key_T, CtrlShift);
            QCOMPARE(w->terminalPanel() && w->terminalPanel()->isVisible(), fromAgent);
        }
        QCOMPARE(runs->runningCount(), 1);
        runs->stopAll();
        QTRY_COMPARE(runs->runningCount(), 0);
    }

    // Lancé de l'appli dans un panneau large, page jamais ouverte : elle prend sa largeur, sans
    // quoi le terminal rétréci couperait ses lignes.
    void largeurVenueDeLAppli()
    {
        const QString file = local(QStringLiteral("a"), "x");
        auto window = openWindow();
        QVERIFY(window);
        const QByteArray line = QByteArray(75, 'x') + "FINDELIGNE";
        QByteArray script = read(QStringLiteral("bin/opencode"));
        write(QStringLiteral("bin/opencode"), script.replace("echo bonjour", QByteArray("echo " + line)));
        window->resize(1500, 800);
        QVERIFY(window->commands()->run(QStringLiteral("app:agents")));
        AgentSpace *space = window->agentSpace();
        space->tabs()->openFile(file);
        auto *splitter = qobject_cast<QSplitter *>(space->panel()->parentWidget());
        QVERIFY(splitter);
        splitter->setSizes({250, 400, 850});
        QTest::qWait(50);
        QPushButton *run = space->panel()->runButton(0);
        QVERIFY(run);
        run->click();
        auto *runs = window->findChild<AgentRuns *>();
        QTRY_COMPARE(runs->runningCount(), 1);
        TerminalPanel *terminal = runs->terminal(file, project());
        QTRY_VERIFY(terminal->terminalWidth() > 750);
        const int width = terminal->terminalWidth();
        QTRY_VERIFY(output(terminal).contains("FINDELIGNE"));

        QVERIFY(window->commands()->run(QStringLiteral("app:code")));
        QVERIFY(window->commands()->run(QStringLiteral("agent:toggle")));
        QVERIFY(terminal->isVisible());
        QTest::qWait(100);
        const int side = qobject_cast<QSplitter *>(window->agentPage()->parentWidget())->width();
        QVERIFY(terminal->terminalWidth() >= std::min(width, side * 4 / 5) - 2);
        QVERIFY(output(terminal).contains("FINDELIGNE"));
        runs->stopAll();
        QTRY_COMPARE(runs->runningCount(), 0);
    }

    // L'inverse : appli jamais ouverte, terminal large dans le code.
    void largeurVenueDuCode()
    {
        const QString file = local(QStringLiteral("a"), "x");
        auto window = openWindow();
        QVERIFY(window);
        window->resize(1500, 800);
        QVERIFY(window->commands()->run(QStringLiteral("agent:toggle")));
        AgentPage *page = window->agentPage();
        Q_EMIT page->widthWanted(700);
        QTest::qWait(50);
        QTest::mouseClick(page->runButton(), Qt::LeftButton);
        auto *runs = window->findChild<AgentRuns *>();
        TerminalPanel *terminal = runs->terminal(file, project());
        QTRY_VERIFY(terminal->terminalWidth() > 650);
        const int width = terminal->terminalWidth();
        Q_EMIT page->link()->linkActivated(QString());
        QTest::qWait(100);
        QVERIFY(terminal->isVisible());
        QVERIFY(terminal->terminalWidth() >= width - 2);
        runs->stopAll();
        QTRY_COMPARE(runs->runningCount(), 0);
    }

    // Fichier disparu pendant le travail (autre branche Git) : l'agent reste visible et arrêtable.
    void fichierDisparuEnCours()
    {
        const QString file = local(QStringLiteral("a"), "x");
        QWidget window;
        AgentRuns runs(&window);
        runs.setProgram(fakeProgram());
        AgentPage page(&runs, globalDir());
        page.setProject(project());
        page.show();
        QTest::mouseClick(page.runButton(), Qt::LeftButton);
        QCOMPARE(runs.runningCount(), 1);
        QTRY_COMPARE(page.runButton()->text(), QStringLiteral("Arrêter"));
        QVERIFY(QFile::remove(file));
        QTest::qWait(500);
        QCOMPARE(runs.runningCount(), 1);
        QVERIFY(page.runButton()->isVisible());
        QVERIFY(runs.terminal(file, project())->isVisible());
        QVERIFY(!page.taskField()->isEnabled());
        QSignalSpy asked(&page, &AgentPage::agentsRequested);
        Q_EMIT page.link()->linkActivated(QString());   // plus de fichier à ouvrir
        QVERIFY(asked.value(0).value(0).toString().isEmpty());

        // Arrêté : sa sortie reste lisible, mais il ne peut pas être relancé.
        QTest::mouseClick(page.runButton(), Qt::LeftButton);
        QTRY_COMPARE(runs.runningCount(), 0);
        QTRY_VERIFY(!page.runButton()->isEnabled());
        QVERIFY(runs.terminal(file, project())->isVisible());
        page.reload();
        QVERIFY(page.note()->isVisible());

        // Fichier revenu : de nouveau proposé.
        local(QStringLiteral("a"), "x");
        page.reload();
        QVERIFY(page.taskField()->isEnabled() && page.runButton()->isEnabled());
    }

    // Même chose dans l'appli : dossier .opencode disparu, puis agent désactivé en cours de route.
    void disparuOuDesactiveDansLAppli()
    {
        const QString file = local(QStringLiteral("a"), "x");
        auto window = openWindow();
        QVERIFY(window);
        QVERIFY(window->commands()->run(QStringLiteral("agent:toggle")));
        QTest::mouseClick(window->agentPage()->runButton(), Qt::LeftButton);
        auto *runs = window->findChild<AgentRuns *>();
        QCOMPARE(runs->runningCount(), 1);
        QVERIFY(QDir(path(QStringLiteral("projet/.opencode"))).removeRecursively());

        // Appli ouverte après coup : il est dans la liste ; choisi, il se suit et s'arrête.
        QVERIFY(window->commands()->run(QStringLiteral("app:agents")));
        AgentSpace *space = window->agentSpace();
        AgentPanel *panel = space->panel();
        QCOMPARE(names(space->entries()), QStringList{QStringLiteral("a")});
        Q_EMIT space->tree()->opened(file);
        QVERIFY(panel->agent());
        QVERIFY(runs->terminal(file, project())->isVisible());
        QVERIFY(!panel->taskField()->isEnabled());
        QCOMPARE(panel->runButton(0)->text(), QStringLiteral("Arrêter"));
        QTest::mouseClick(panel->runButton(0), Qt::LeftButton);
        QTRY_COMPARE(runs->runningCount(), 0);
        QTest::qWait(400);   // liste relue : sa sortie reste, il ne se relance pas
        QVERIFY(runs->terminal(file, project())->isVisible());
        QCOMPARE(panel->runButton(0)->text(), QStringLiteral("Lancer"));
        QVERIFY(!panel->runButton(0)->isEnabled());
        QVERIFY(!QFile::exists(file));

        // Fichier revenu : relancé, puis désactivé pendant qu'il travaille.
        local(QStringLiteral("a"), "x");
        space->reload();
        QVERIFY(panel->runButton(0)->isEnabled() && panel->taskField()->isEnabled());
        panel->runButton(0)->click();
        QTRY_COMPARE(runs->runningCount(), 1);
        local(QStringLiteral("a"), "---\ndisable: true\n---\n");
        space->reload();
        QVERIFY(panel->agent()->agent.disabled);
        QTRY_COMPARE(panel->runButton(0)->text(), QStringLiteral("Arrêter"));
        QVERIFY(panel->runButton(0)->isVisible() && runs->terminal(file, project())->isVisible());
        panel->runButton(0)->click();
        QTRY_COMPARE(runs->runningCount(), 0);
        QTRY_VERIFY(!panel->taskField()->isVisible());
    }

    // Agent renommé puis relancé dans le même dossier : les messages donnent son nouveau nom.
    void nomApresRenommage()
    {
        QWidget window;
        AgentRuns runs(&window);
        runs.setProgram(fakeProgram());
        AgentTerminals host(&runs);
        QSignalSpy finished(&runs, &AgentRuns::finished);
        write(QStringLiteral("projet/fin"), "x");
        AgentCatalog::Entry agent;
        agent.path = QStringLiteral("/ancien.md");
        agent.name = QStringLiteral("ancien");
        QCOMPARE(runs.start(agent, project(), QStringLiteral("x"), &host), QString());
        QTRY_COMPARE(finished.size(), 1);
        runs.renameAgent(QStringLiteral("/ancien.md"), QStringLiteral("/neuf.md"));
        agent.path = QStringLiteral("/neuf.md");
        agent.name = QStringLiteral("neuf");
        QCOMPARE(runs.start(agent, project(), QStringLiteral("x"), &host), QString());
        QTRY_COMPARE(finished.size(), 2);
        QCOMPARE(finished.at(1).first().toString(), QStringLiteral("neuf"));
    }
};

QTEST_MAIN(TestAgentPage)
#include "tst_agentpage.moc"
