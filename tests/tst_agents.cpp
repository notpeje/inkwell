// Agents opencode : lecture des fichiers, liste, lancement et arrêt (faux programme), appli.

#include "app/BackupStore.h"
#include "app/CommandRegistry.h"
#include "app/FileActions.h"
#include "app/MainWindow.h"
#include "config/Config.h"
#include "editor/AppColor.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "ui/GitChangesView.h"
#include "notebook/NotebookSpace.h"
#include "opencode/AgentCatalog.h"
#include "opencode/AgentFile.h"
#include "opencode/AgentPanel.h"
#include "opencode/AgentRuns.h"
#include "opencode/AgentSpace.h"
#include "opencode/AgentTerminals.h"
#include "opencode/AgentTree.h"
#include "opencode/NewAgentDialog.h"
#include "terminal/TerminalPanel.h"
#include "ui/AppBar.h"
#include "ui/AppButton.h"

#include <qtermwidget.h>

#include <QBuffer>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QLabel>
#include <QSet>
#include <QLineEdit>
#include <QProcess>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <csignal>
#include <memory>

using State = AgentRuns::State;
using Kind = AgentCatalog::Kind;

class TestAgents : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;

    QString path(const QString &name) const { return m_tmp->filePath(name); }
    QString write(const QString &name, const QByteArray &text)
    {
        const QString file = path(name);
        QDir().mkpath(QFileInfo(file).path());
        QFile f(file);
        if (!f.open(QIODevice::WriteOnly) || f.write(text) != text.size())
            return {};
        return file;
    }
    QByteArray read(const QString &name) const
    {
        QFile f(path(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    QString folder(const QString &name)
    {
        QDir().mkpath(path(name));
        return QFileInfo(path(name)).canonicalFilePath();
    }
    // Note ses arguments et son dossier dans le dossier de travail, puis attend « fin ».
    QString fakeProgram(const QByteArray &extra = {})
    {
        const QString program = write(QStringLiteral("bin/opencode"),
                                      "#!/bin/sh\n" + extra
                                          + "printf '%s\\n' \"$PWD\" \"$@\" > trace.tmp\necho $$ > pid\nmv trace.tmp trace\n"
                                            "echo bonjour\nn=0\nwhile [ ! -e fin ] && [ $n -lt 300 ]; do sleep 0.05; n=$((n+1)); done\n");
        QFile::setPermissions(program, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return program;
    }
    static AgentCatalog::Entry agentEntry(const QString &file, const QString &name)
    {
        AgentCatalog::Entry entry;
        entry.path = file;
        entry.name = name;
        return entry;
    }
    static QStringList names(const QList<AgentCatalog::Entry> &entries)
    {
        QStringList list;
        for (const AgentCatalog::Entry &entry : entries)
            list << entry.name;
        return list;
    }

private Q_SLOTS:
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        QVERIFY(m_tmp->isValid());
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(path(QStringLiteral("xdg"))));
    }
    void cleanup() { m_tmp.reset(); }

    void enTeteV2()
    {
        const AgentFile file = AgentFile::parse(QStringLiteral(
            "---\n"
            "name: \"chef: audit\"   # nom\n"
            "description: Relit # tout\n"
            "mode: all\n"
            "model: anthropic/claude\n"
            "permissions:\n"
            "  - action: \"*\"\n"
            "    effect: deny\n"
            "  # commentaire\n"
            "  - { action: edit, resource: \"a, b/*\", effect: ask }\n"
            "  - action: subagent\n"
            "    resource: relecteur\n"
            "    effect: allow\n"
            "  - action: subagent\n"
            "    resource: correcteur\n"
            "    effect: allow\n"
            "steps: 5\n"
            "---\nmode: subagent\n"));
        QCOMPARE(file.name, QStringLiteral("chef: audit"));
        QCOMPARE(file.description, QStringLiteral("Relit"));
        QCOMPARE(file.mode, QStringLiteral("all"));
        QCOMPARE(file.model, QStringLiteral("anthropic/claude"));
        QVERIFY(!file.rulesUnread);
        QCOMPARE(file.rules.size(), 4);
        QCOMPARE(file.rules.at(1), (AgentRule{"edit", "a, b/*", "ask"}));
        QCOMPARE(file.calls(), (QStringList{"relecteur", "correcteur"}));
        QVERIFY(file.isChief());
        QVERIFY(!file.mayLeaveFolder());
    }

    void enTeteV1()
    {
        const AgentFile file = AgentFile::parse(QStringLiteral(
            "---\nmode: subagent\ndisable: true\npermission:\n  edit: deny\n  bash:\n    \"*\": ask\n    \"git diff\": allow\n"
            "  external_directory: deny\ntools:\n  write: false\n---\n"));
        QVERIFY(file.isSubagent() && file.disabled && !file.rulesUnread);
        QCOMPARE(file.rules, (QList<AgentRule>{{"edit", "*", "deny"}, {"shell", "*", "ask"}, {"shell", "git diff", "allow"},
                                               {"external_directory", "*", "deny"}, {"edit", "*", "deny"}}));
        QVERIFY(!file.mayLeaveFolder());
    }

    // Les dossiers opencode donnés en exemple dans la page de présentation.
    void exemplesDeLaPresentation()
    {
        const QDir dir(QStringLiteral(IK_TEST_DATA "/../../docs/presentation/opencode"));
        const QString everywhere = dir.filePath(QStringLiteral("partout"));
        const QList<AgentCatalog::Entry> entries = AgentCatalog::scan({}, everywhere)
                                                   + AgentCatalog::scan(dir.filePath(QStringLiteral("meteo")), everywhere);
        QStringList agents;
        int chiefs = 0;
        QSet<AgentCatalog::Kind> kinds;
        for (const AgentCatalog::Entry &entry : entries) {
            kinds << entry.kind;
            if (entry.kind == AgentCatalog::Kind::Agent)
                agents << entry.name;
        }
        QCOMPARE(agents.size(), 4);
        QCOMPARE(kinds.size(), 4);   // agents, commandes, skills et réglages
        for (const AgentCatalog::Entry &entry : entries) {
            if (entry.name.endsWith(QLatin1String(".json"))) {
                QFile in(entry.path);
                QVERIFY2(in.open(QIODevice::ReadOnly) && QJsonDocument::fromJson(in.readAll()).isObject(), qPrintable(entry.path));
            }
            if (entry.kind != AgentCatalog::Kind::Agent)
                continue;
            const AgentFile &file = entry.agent;
            QVERIFY2(!file.description.isEmpty() && !file.rules.isEmpty() && !file.rulesUnread, qPrintable(entry.name));
            QVERIFY2(!file.mayLeaveFolder() && !file.isSubagent(), qPrintable(entry.name));
            for (const QString &called : file.calls())
                QVERIFY2(agents.contains(called), qPrintable(entry.name + u' ' + called));
            chiefs += file.isChief();
        }
        QCOMPARE(chiefs, 2);
    }

    void reglesAmbigues()
    {
        // Pas de règle : tout est permis. Une règle qu'on ne comprend pas est signalée.
        QVERIFY(AgentFile::parse(QStringLiteral("Bonjour")).mayLeaveFolder());
        QVERIFY(AgentFile::parse(QString()).rules.isEmpty());
        for (const char *bad : {"permissions: *ancre", "permissions:\n  - action: edit\n    effect: peut-être",
                                "permissions:\n  - [edit, deny]", "permission:\n  edit: jamais", "permissions:\n  - {action: edit"})
            QVERIFY2(AgentFile::parse(QStringLiteral("---\n%1\n---\n").arg(QLatin1String(bad))).rulesUnread, bad);
        const auto rules = [](const char *text) { return AgentFile::parse(QStringLiteral("---\npermissions:\n%1\n---\n").arg(QLatin1String(text))); };
        // La dernière règle l'emporte.
        const AgentFile undone = rules("- {action: subagent, resource: a, effect: allow}\n- {action: subagent, effect: deny}");
        QVERIFY(!undone.isChief());
        QVERIFY(undone.mayLeaveFolder());
        // Fermé en partie seulement, ou rouvert en partie : il peut sortir.
        QVERIFY(rules("- {action: external_directory, resource: /etc, effect: deny}").mayLeaveFolder());
        QVERIFY(rules("- {action: external_directory, effect: deny}\n- {action: external_directory, resource: /etc, effect: allow}").mayLeaveFolder());
    }

    void liste()
    {
        const QString global = path(QStringLiteral("xdg/opencode"));
        write(QStringLiteral("xdg/opencode/agents/zoe.md"), "simple");
        write(QStringLiteral("xdg/opencode/agents/equipe/relecteur.md"), "---\nmode: subagent\n---\n");
        write(QStringLiteral("xdg/opencode/agent/chef.md"),
              "---\npermissions:\n  - {action: subagent, resource: equipe/relecteur, effect: allow}\n---\n");
        write(QStringLiteral("xdg/opencode/agents/piège\nligne.md"), "x");
        write(QStringLiteral("xdg/opencode/commands/bilan.md"), "x");
        write(QStringLiteral("xdg/opencode/skills/tri/SKILL.md"), "x");
        write(QStringLiteral("xdg/opencode/opencode.json"), "{}");
        write(QStringLiteral("xdg/opencode/auth.json"), "secret");
        const QList<AgentCatalog::Entry> entries = AgentCatalog::scan({}, global);
        QCOMPARE(names(entries), (QStringList{"chef", "equipe/relecteur", "zoe", "bilan", "tri", "opencode.json"}));
        QCOMPARE(entries.at(3).kind, Kind::Command);
        QCOMPARE(entries.at(4).kind, Kind::Skill);
        QVERIFY(entries.at(0).project.isEmpty());

        write(QStringLiteral("projet/.opencode/agents/local.md"), "x");
        write(QStringLiteral("projet/AGENTS.md"), "x");
        const QList<AgentCatalog::Entry> local = AgentCatalog::scan(path(QStringLiteral("projet")), global);
        QCOMPARE(names(local), (QStringList{"local", "AGENTS.md"}));
        QCOMPARE(local.first().project, path(QStringLiteral("projet")));
        QVERIFY(AgentCatalog::scan(path(QStringLiteral("absent")), global).isEmpty());
        QCOMPARE(AgentCatalog::globalDir(), global);
    }

    void dossiersRefuses()
    {
        const QString home = QDir::homePath();
        QCOMPARE(AgentRuns::expanded(QStringLiteral("~/a")), home + QStringLiteral("/a"));
        QCOMPARE(AgentRuns::shortened(home + QStringLiteral("/a")), QStringLiteral("~/a"));
        QCOMPARE(AgentRuns::shortened(home + QStringLiteral("x")), home + QStringLiteral("x"));
        QFile::link(home, path(QStringLiteral("lien")));
        for (const QString &bad : QStringList{QStringLiteral("/"), QStringLiteral("~"), home, home + QStringLiteral("/"), path(QStringLiteral("lien")),
                                   path(QStringLiteral("absent")), QStringLiteral("relatif"), QString("")})
            QVERIFY2(!AgentRuns::folderError(bad).isEmpty(), qPrintable(bad));
        const QString good = folder(QStringLiteral("travail"));
        QCOMPARE(AgentRuns::folderError(good), QString());
        QVERIFY(!AgentRuns::isInGit(good));
        folder(QStringLiteral(".git"));
        QVERIFY(AgentRuns::isInGit(good));
    }

    void lancerEtArreter()
    {
        QWidget window;
        AgentRuns runs(&window);
        AgentTerminals stack(&runs);
        runs.setProgram(fakeProgram());
        const QString agent = QStringLiteral("/agents/a.md");
        QStringList dirs;
        for (int i = 0; i < 6; ++i)
            dirs << folder(QStringLiteral("d %1").arg(i));
        // Dossier avec une espace, nom et consigne qui ressemblent à des options ou à du shell.
        const QString task = QStringLiteral("--auto $(touch pirate) ; touch pirate");
        QCOMPARE(runs.start(agentEntry(agent, QStringLiteral("--piege")), dirs[0], task, &stack), QString());
        QCOMPARE(runs.state(agent, dirs[0]), State::Running);
        QTRY_VERIFY(QFile::exists(dirs[0] + QStringLiteral("/trace")));
        QCOMPARE(QString::fromUtf8(read(QStringLiteral("d 0/trace"))).split(QLatin1Char('\n'), Qt::SkipEmptyParts),
                 (QStringList{dirs[0], "run", "--standalone", "--agent=--piege", "--", task}));
        QVERIFY(!QFile::exists(dirs[0] + QStringLiteral("/pirate")));

        // Un seul agent par dossier, même par un lien ; quatre en tout.
        QFile::link(dirs[0], path(QStringLiteral("lien")));
        QVERIFY(!runs.start(agentEntry(QStringLiteral("/agents/b.md"), QStringLiteral("b")), path(QStringLiteral("lien")), task, &stack).isEmpty());
        for (int i = 1; i < AgentRuns::MaxRunning; ++i)
            QCOMPARE(runs.start(agentEntry(agent, QStringLiteral("a")), dirs[i], task, &stack), QString());
        QVERIFY(!runs.start(agentEntry(agent, QStringLiteral("a")), dirs[4], task, &stack).isEmpty());
        QCOMPARE(runs.runningCount(agent), 4);
        QCOMPARE(runs.runningAgents(), QStringList{agent});

        // Fin normale : la sortie reste, puis on relance au même endroit.
        write(QStringLiteral("d 0/fin"), "x");
        QTRY_COMPARE(runs.state(agent, dirs[0]), State::Done);
        QVERIFY(runs.terminal(agent, dirs[0]));
        QFile::remove(dirs[0] + QStringLiteral("/fin"));
        QCOMPARE(runs.start(agentEntry(agent, QStringLiteral("a")), dirs[0], task, &stack), QString());
        QCOMPARE(runs.state(agent, dirs[0]), State::Running);

        for (int i = 0; i < 4; ++i)
            QTRY_VERIFY(QFile::exists(dirs[i] + QStringLiteral("/pid")));
        QTest::qWait(50);
        runs.stopAll();
        QTRY_COMPARE(runs.runningCount(), 0);
        for (int i = 0; i < 4; ++i)
            QVERIFY(::kill(read(QStringLiteral("d %1/pid").arg(i)).trimmed().toInt(), 0) != 0);
        runs.forget(agent, dirs[0]);
        QCOMPARE(runs.state(agent, dirs[0]), State::None);

        QFile::remove(path(QStringLiteral("bin/opencode")));
        QVERIFY(runs.start(agentEntry(agent, QStringLiteral("a")), dirs[0], task, &stack).contains(QStringLiteral("introuvable")));
    }

    void fondDuTerminal()
    {
        for (const char *id : {"agents", "cahier", "papier", "#ffffff", "#000000"}) {
            const Theme theme = AppColor::theme(QLatin1String(id));
            const Theme terminal = AgentRuns::terminalTheme(theme);
            QVERIFY2(terminal.panelBackground.lightness() <= theme.background.lightness(), id);
            QVERIFY(terminal.name != theme.name);
        }
    }

    // Fini, échoué ou arrêté : ce qu'il a écrit reste à l'écran.
    void reponseGardee()
    {
        QWidget window;
        AgentRuns runs(&window);
        AgentTerminals stack(&runs);
        stack.resize(600, 300);
        stack.show();
        const QString dir = folder(QStringLiteral("d"));
        const QString agent = QStringLiteral("/a.md");
        for (const char *end : {"exit 0", "exit 3", "kill -9 $$"}) {
            const QString program = write(QStringLiteral("bin/bref"), QByteArray("#!/bin/sh\necho Une seule phrase.\n") + end + "\n");
            QFile::setPermissions(program, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
            runs.setProgram(program);
            QCOMPARE(runs.start(agentEntry(agent, QStringLiteral("a")), dir, QStringLiteral("x"), &stack), QString());
            QTRY_COMPARE(runs.state(agent, dir), State::Done);
            QTest::qWait(300);
            auto *term = runs.terminal(agent, dir)->findChild<QTermWidget *>();
            QVERIFY(term && term->focusProxy());
            QVERIFY2(term->isVisible() && term->focusProxy()->isVisible(), end);   // l'affichage lui-même
            QBuffer text;
            QVERIFY(text.open(QIODevice::ReadWrite));
            term->saveHistory(&text);
            QVERIFY2(text.data().contains("Une seule phrase."), end);
        }
    }

    void arretForce()
    {
        QWidget window;
        AgentRuns runs(&window);
        AgentTerminals stack(&runs);
        runs.setProgram(fakeProgram("trap '' TERM HUP INT\n"));
        const QString dir = folder(QStringLiteral("d"));
        QCOMPARE(runs.start(agentEntry(QStringLiteral("/a.md"), QStringLiteral("a")), dir, QStringLiteral("x"), &stack), QString());
        QTRY_VERIFY(QFile::exists(dir + QStringLiteral("/trace")));
        runs.stop(QStringLiteral("/a.md"), dir);
        QTRY_COMPARE_WITH_TIMEOUT(runs.runningCount(), 0, TerminalPanel::StopDelay + 3000);
    }

    void nouvelAgent()
    {
        for (const char *good : {"relecteur", "audit-sécu_2", "a.b"})
            QVERIFY2(NewAgentDialog::isValidName(QString::fromUtf8(good)), good);
        for (const char *bad : {"", "-a", ".a", "a/b", "a b", "a\n", "..", "a:b"})
            QVERIFY2(!NewAgentDialog::isValidName(QString::fromUtf8(bad)), bad);
        const AgentFile file = AgentFile::parse(QString::fromUtf8(NewAgentDialog::content(QStringLiteral("x"))));
        QVERIFY(!file.rulesUnread && !file.mayLeaveFolder() && !file.isChief() && !file.isSubagent());
    }

    void dansLaFenetre()
    {
        const QString global = write(QStringLiteral("xdg/opencode/agents/audit.md"), "---\nmode: all\n---\nAudit\n");
        const QString chief = write(QStringLiteral("xdg/opencode/agents/chef.md"),
                                    "---\npermissions:\n  - {action: subagent, resource: audit, effect: allow}\n---\n");
        const QString rules = write(QStringLiteral("xdg/opencode/AGENTS.md"), "règles");
        const QString local = write(QStringLiteral("projet/.opencode/agents/local.md"), "local");
        const QString work = folder(QStringLiteral("travail"));
        const QString other = folder(QStringLiteral("travail 2"));
        write(QStringLiteral("cahier/a.md"), "a");
        const QString config = write(QStringLiteral("config.json"),
                                     "{ \"notebook\": { \"path\": \"" + path(QStringLiteral("cahier")).toUtf8()
                                         + "\" }, \"opencode\": { \"program\": \"" + fakeProgram().toUtf8() + "\" } }");
        MainWindow window(config);
        window.show();
        window.openProject(path(QStringLiteral("projet")));
        QTest::mouseClick(window.appBar()->button(AppBar::App::Agents), Qt::LeftButton);
        AgentSpace *space = window.agentSpace();
        QVERIFY(space);
        AgentPanel *panel = space->panel();
        QCOMPARE(names(space->entries()), (QStringList{"chef", "audit", "AGENTS.md", "local"}));
        QCOMPARE(space->tree()->topLevelItemCount(), 3);
        QCOMPARE(space->tree()->topLevelItem(1)->text(0), QStringLiteral("Seulement dans projet"));

        // Fichier ordinaire : colonne vide. Agent : rien ne part tout seul.
        Q_EMIT space->tree()->opened(rules);
        QVERIFY(!panel->agent() && panel->isVisible());
        QVERIFY(!panel->taskField()->isVisible());
        Q_EMIT space->tree()->opened(global);
        QVERIFY(panel->agent() && panel->taskField()->isVisible());
        QCOMPARE(panel->task(), AgentPanel::defaultTask());
        QVERIFY(panel->summary()->text().contains(QStringLiteral("hors du dossier")));
        QCOMPARE(space->runs()->runningCount(), 0);

        // Dossiers retenus dans config.json, jamais dans l'agent.
        QString chosen = work;
        space->setFolderAsker([&chosen] { return chosen; });
        Q_EMIT panel->addFolderRequested();
        chosen = other;
        Q_EMIT panel->addFolderRequested();
        chosen = QStringLiteral("/");
        Q_EMIT panel->addFolderRequested();
        const QStringList both = {AgentRuns::shortened(work), AgentRuns::shortened(other)};
        QCOMPARE(window.config()->agents().folders.value(QStringLiteral("audit")), both);
        QCOMPARE(read(QStringLiteral("xdg/opencode/agents/audit.md")), QByteArray("---\nmode: all\n---\nAudit\n"));

        // Lancer enregistre d'abord ; les boutons gardent leur place.
        QCoreApplication::processEvents();
        const int left = panel->openButton(0)->mapTo(panel, QPoint()).x();
        EditorTab *editor = space->tabs()->currentEditor();
        editor->append(QStringLiteral("Suite\n"));
        panel->taskField()->setText(QStringLiteral("Regarde"));
        QTest::mouseClick(panel->runButton(0), Qt::LeftButton);
        QTRY_COMPARE(space->runs()->state(global, work), State::Running);
        QVERIFY(!editor->isModified());
        QVERIFY(read(QStringLiteral("xdg/opencode/agents/audit.md")).endsWith("Suite\n"));
        QTRY_VERIFY(read(QStringLiteral("travail/trace")).endsWith("--agent=audit\n--\nRegarde\n"));
        QTRY_COMPARE(panel->runButton(0)->text(), QStringLiteral("Arrêter"));
        QCoreApplication::processEvents();
        QCOMPARE(panel->openButton(0)->mapTo(panel, QPoint()).x(), left);
        QCOMPARE(panel->openButton(1)->mapTo(panel, QPoint()).x(), left);
        QCOMPARE(space->tree()->topLevelItem(0)->child(1)->text(1), QStringLiteral("● 1"));

        // En cours : ni renommé ni jeté ; un autre fichier ne l'arrête pas.
        Q_EMIT space->tree()->trashRequested(global);
        QVERIFY(QFile::exists(global));
        Q_EMIT space->tree()->opened(chief);
        Q_EMIT panel->agentRequested(QStringLiteral("audit"));
        QCOMPARE(panel->agent()->path, global);
        QCOMPARE(space->runs()->runningCount(), 1);

        // Fermer la fenêtre : demandé d'abord.
        int asked = 0;
        space->runs()->setConfirm([&asked](const QString &) { ++asked; return false; });
        QVERIFY(!window.close());
        QCOMPARE(asked, 1);
        QCOMPARE(space->runs()->runningCount(), 1);
        write(QStringLiteral("travail/fin"), "x");
        QTRY_COMPARE(space->runs()->state(global, work), State::Done);

        // Renommé : ses dossiers suivent.
        space->fileActions()->setNameAsker([](const QString &, const QString &) { return QStringLiteral("securite.md"); });
        Q_EMIT space->tree()->renameRequested(global);
        QCOMPARE(window.config()->agents().folders.value(QStringLiteral("securite")), both);
        QVERIFY(!window.config()->agents().folders.contains(QStringLiteral("audit")));
        QCOMPARE(panel->agent()->name, QStringLiteral("securite"));

        // Agent du projet : lui seul, sans liste.
        Q_EMIT space->tree()->opened(local);
        QCOMPARE(panel->currentFolder(), AgentRuns::shortened(path(QStringLiteral("projet"))));

        space->setAgentAsker([](const QString &project) { return AgentSpace::NewAgent{QStringLiteral("neuf"), project == QLatin1String("projet")}; });
        space->newAgent();
        QVERIFY(QFile::exists(path(QStringLiteral("projet/.opencode/agents/neuf.md"))));
        QCOMPARE(panel->agent()->name, QStringLiteral("neuf"));

        // Ouvrir : le dossier remplace le projet du code, et la liste le suit.
        Q_EMIT panel->openRequested(AgentRuns::shortened(work));
        QVERIFY(window.inCode());
        QCOMPARE(window.projectDir(), work);
        QCOMPARE(names(space->entries()), (QStringList{"chef", "securite", "AGENTS.md"}));
        QVERIFY(window.close());
    }

    // Fenêtre avec un agent global « audit » lançable dans « travail », et l'appli ouverte.
    std::unique_ptr<MainWindow> openWindow(const QByteArray &agent = "---\nmode: all\n---\nAudit\n")
    {
        write(QStringLiteral("xdg/opencode/agents/audit.md"), agent);
        write(QStringLiteral("cahier/a.md"), "a");
        folder(QStringLiteral("travail"));
        folder(QStringLiteral("projet"));
        const QString config = write(QStringLiteral("config.json"),
                                     "{ \"notebook\": { \"path\": \"" + path(QStringLiteral("cahier")).toUtf8()
                                         + "\" }, \"opencode\": { \"program\": \"" + fakeProgram().toUtf8()
                                         + "\", \"folders\": { \"audit\": [\"" + path(QStringLiteral("travail")).toUtf8() + "\"] } } }");
        auto window = std::make_unique<MainWindow>(config);
        window->show();
        window->openProject(path(QStringLiteral("projet")));
        QTest::mouseClick(window->appBar()->button(AppBar::App::Agents), Qt::LeftButton);
        Q_EMIT window->agentSpace()->tree()->opened(path(QStringLiteral("xdg/opencode/agents/audit.md")));
        return window;
    }
    void git(const QString &dir, const QStringList &args)
    {
        QProcess process;
        process.start(QStringLiteral("git"), QStringList{QStringLiteral("-C"), dir} + args);
        QVERIFY(process.waitForFinished());
        QCOMPARE(process.exitCode(), 0);
    }

private Q_SLOTS:
    // Fermeture annulée à cause d'un agent : le cahier garde ses copies de secours.
    void fermetureAnnulee()
    {
        auto window = openWindow();
        QVERIFY(window->commands()->run(QStringLiteral("notebook:toggle")));
        QVERIFY(window->inNotebook());
        QVERIFY(window->commands()->run(QStringLiteral("app:agents")));
        AgentSpace *space = window->agentSpace();
        QTest::mouseClick(space->panel()->runButton(0), Qt::LeftButton);
        QTRY_COMPARE(space->runs()->runningCount(), 1);
        space->runs()->setConfirm([](const QString &) { return false; });
        QVERIFY(!window->close());
        EditorTab *note = window->notebook()->tabs()->openFile(path(QStringLiteral("cahier/a.md")));
        QVERIFY(note);
        note->setText(QStringLiteral("SECOURS"));
        auto *backups = window->notebook()->findChild<BackupStore *>();
        QVERIFY(backups);
        backups->flush();
        bool saved = false;
        QDirIterator it(m_tmp->path(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile file(it.next());
            saved = saved || (file.fileName() != path(QStringLiteral("cahier/a.md")) && file.open(QIODevice::ReadOnly)
                              && file.readAll().contains("SECOURS"));
        }
        QVERIFY(saved);
        write(QStringLiteral("travail/fin"), "x");
        QTRY_COMPARE(space->runs()->runningCount(), 0);
    }

    // « Ouvrir » un dossier sans Git ne doit rien faire surgir dans un projet ouvert plus tard.
    void ouvrirSansGit()
    {
        const QString repo = folder(QStringLiteral("depot"));
        git(repo, {"init", "-q"});
        write(QStringLiteral("depot/nouveau.txt"), "x");
        auto window = openWindow();
        Q_EMIT window->agentSpace()->panel()->openRequested(path(QStringLiteral("travail")));
        QTest::qWait(500);
        window->openProject(repo);
        QTest::qWait(1000);
        const auto *page = window->findChild<GitChangesView *>();
        QVERIFY(!page || !page->isVisible());
        // Le même geste sur un dépôt modifié la montre.
        Q_EMIT window->agentSpace()->panel()->openRequested(repo);
        QTRY_VERIFY(window->findChild<GitChangesView *>() && window->findChild<GitChangesView *>()->isVisible());
    }

    // Agent en lien symbolique (dotfiles) : renommer agit sur le lien, pas sur sa cible.
    void agentEnLien()
    {
        auto window = openWindow();
        const QString target = write(QStringLiteral("dotfiles/lie.md"), "lié");
        const QString link = path(QStringLiteral("xdg/opencode/agents/lie.md"));
        QVERIFY(QFile::link(target, link));
        AgentSpace *space = window->agentSpace();
        space->reload();
        QString shown;
        for (const AgentCatalog::Entry &entry : space->entries()) {
            if (entry.name == QLatin1String("lie"))
                shown = entry.path;
        }
        QVERIFY(!shown.isEmpty());
        space->fileActions()->setNameAsker([](const QString &, const QString &) { return QStringLiteral("neuf.md"); });
        Q_EMIT space->tree()->renameRequested(shown);
        QVERIFY(QFile::exists(target));
        const QString renamed = path(QStringLiteral("xdg/opencode/agents/neuf.md"));
        QVERIFY(QFileInfo(renamed).isSymLink() && QFile::exists(renamed));
        // Ouvert, il est reconnu comme agent, et c'est le lien qui irait à la corbeille. Rien n'y est
        // mis : absente d'un conteneur, elle ouvrirait un message que personne ne fermerait.
        Q_EMIT space->tree()->opened(renamed);
        QCOMPARE(space->panel()->agent()->name, QStringLiteral("neuf"));
        QString question;
        space->fileActions()->setConfirmer([&question](const QString &text) {
            question = text;
            return false;
        });
        Q_EMIT space->tree()->trashRequested(space->panel()->agent()->path);
        QVERIFY2(question.contains(QStringLiteral("neuf.md")), qPrintable(question));
    }

    // Fichier changé en place par un autre programme : les règles montrées suivent.
    void reglesRelues()
    {
        auto window = openWindow("---\npermissions:\n  - {action: external_directory, effect: deny}\n---\n");
        QLabel *summary = window->agentSpace()->panel()->summary();
        QVERIFY(!summary->text().contains(QStringLiteral("hors du dossier")));
        QTest::qWait(300);
        write(QStringLiteral("xdg/opencode/agents/audit.md"), "---\nmode: all\n---\nouvert\n");
        QTRY_VERIFY_WITH_TIMEOUT(summary->text().contains(QStringLiteral("hors du dossier")), 3000);
    }

    // Renommé sans « .md » : il reste un agent, avec ses dossiers.
    void renommeSansExtension()
    {
        auto window = openWindow();
        AgentSpace *space = window->agentSpace();
        space->fileActions()->setNameAsker([](const QString &, const QString &) { return QStringLiteral("securite"); });
        Q_EMIT space->tree()->renameRequested(path(QStringLiteral("xdg/opencode/agents/audit.md")));
        QCOMPARE(names(space->entries()), QStringList{QStringLiteral("securite")});
        QVERIFY(window->config()->agents().folders.contains(QStringLiteral("securite")));
    }

    void descriptionSurPlusieursLignes()
    {
        QCOMPARE(AgentFile::parse(QStringLiteral("---\ndescription: >\n  Relit\n  tout\nmode: all\n---\n")).description,
                 QStringLiteral("Relit tout"));
        QCOMPARE(AgentFile::parse(QStringLiteral("---\ndescription: >-\n  Relit\n---\n")).description, QStringLiteral("Relit"));
    }

    // Le dossier a un agent du même nom : opencode prendrait celui-là, pas celui affiché.
    void agentMasqueParLeDossier()
    {
        write(QStringLiteral("travail/.opencode/agents/audit.md"), "---\nmode: all\n---\nautre\n");
        auto window = openWindow();
        AgentSpace *space = window->agentSpace();
        QSignalSpy messages(space, &AppSpace::message);
        QTest::mouseClick(space->panel()->runButton(0), Qt::LeftButton);
        QTRY_VERIFY(space->runs()->runningCount() == 1 || !messages.isEmpty());
        QVERIFY(!messages.isEmpty());
        QCOMPARE(space->runs()->runningCount(), 0);
    }

    // Une seule exécution pour deux piles : visible et arrêtable de l'autre côté, sortie comprise.
    void uneExecutionDeuxPiles()
    {
        QWidget window;
        AgentRuns runs(&window);
        AgentTerminals code(&runs);
        AgentTerminals app(&runs);
        for (AgentTerminals *stack : {&code, &app}) {
            stack->resize(500, 300);
            stack->show();
        }
        const Theme theme = AppColor::theme(QStringLiteral("papier"));
        app.setTheme(theme);
        runs.setProgram(fakeProgram());
        const QString dir = folder(QStringLiteral("d"));
        const AgentCatalog::Entry agent = agentEntry(QStringLiteral("/a.md"), QStringLiteral("a"));
        QCOMPARE(runs.start(agent, dir, QStringLiteral("x"), &code), QString());
        QTRY_VERIFY(QFile::exists(dir + QStringLiteral("/pid")));
        TerminalPanel *terminal = runs.terminal(agent.path, dir);
        QCOMPARE(code.currentWidget(), terminal);
        QTest::qWait(200);

        // Plus étroite, l'autre pile demande la place de ne rien couper.
        app.resize(200, 300);
        QSignalSpy wanted(&app, &AgentTerminals::widthWanted);
        app.showRun(agent.path, dir, QString());
        QCOMPARE(wanted.size(), 1);
        QCOMPARE(app.currentWidget(), terminal);
        QVERIFY(terminal->isVisible() && code.indexOf(terminal) < 0);
        QCOMPARE(runs.runningCount(), 1);
        QVERIFY(!runs.start(agent, dir, QStringLiteral("x"), &app).isEmpty());   // toujours un seul par dossier

        QBuffer text;
        QVERIFY(text.open(QIODevice::ReadWrite));
        terminal->terminal()->saveHistory(&text);
        QVERIFY(text.data().contains("bonjour"));
        QSignalSpy finished(&runs, &AgentRuns::finished);
        runs.stop(agent.path, dir);
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(finished.first(), (QVariantList{QStringLiteral("a"), dir}));

        // Finie, elle revient avec sa sortie ; relancée, elle reste à sa place.
        code.showRun(agent.path, dir, QString());
        QCOMPARE(code.currentWidget(), terminal);
        QBuffer again;
        QVERIFY(again.open(QIODevice::ReadWrite));
        terminal->terminal()->saveHistory(&again);
        QVERIFY(again.data().contains("bonjour"));
        app.showRun(QStringLiteral("/b.md"), dir, QStringLiteral("rien"));
        QCOMPARE(qobject_cast<QLabel *>(app.currentWidget())->text(), QStringLiteral("rien"));
        QCOMPARE(runs.lastAgent(dir), agent.path);
    }

    // Fenêtre détruite pendant qu'un agent tourne.
    void fermeturePendantLeTravail()
    {
        auto window = openWindow();
        AgentSpace *space = window->agentSpace();
        QTest::mouseClick(space->panel()->runButton(0), Qt::LeftButton);
        QTRY_VERIFY(QFile::exists(path(QStringLiteral("travail/trace"))));
        const int pid = read(QStringLiteral("travail/pid")).trimmed().toInt();
        space->runs()->setConfirm([](const QString &) { return true; });
        QVERIFY(window->close());
        window.reset();
        QTRY_VERIFY(::kill(pid, 0) != 0);
    }
};

QTEST_MAIN(TestAgents)
#include "tst_agents.moc"
