// Mode cahier : bascule, étanchéité des deux espaces, enregistrement automatique, état gardé
// dans le dossier du cahier. Et la réécriture d'une note par l'IA, ou la rédaction d'une
// fiche d'après un texte collé, à valider.

#include "FakeAiServer.h"

#include "ai/AiNoteWriter.h"
#include "app/CommandRegistry.h"
#include "app/FileActions.h"
#include "app/MainWindow.h"
#include "app/SearchController.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/Theme.h"
#include "notebook/NotebookClaim.h"
#include "notebook/NotebookLocator.h"
#include "notebook/NotebookSpace.h"
#include "notebook/NoteSaver.h"
#include "project/FileSearch.h"
#include "project/FileTree.h"
#include "ui/AiProposalView.h"
#include "ui/EditorStatus.h"
#include "ui/FindBar.h"
#include "ui/MarkdownView.h"
#include "ui/MenuButton.h"
#include "ui/NoticeBar.h"
#include "ui/SearchResultsView.h"
#include "ui/StatusItem.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileSystemModel>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <memory>

#include <sys/stat.h>

namespace {

void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

} // namespace

class TestNotebook : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;
    QString m_config, m_project, m_notebook;

    std::unique_ptr<MainWindow> open()
    {
        return std::make_unique<MainWindow>(m_config);
    }
    static void toggle(MainWindow &w) { QVERIFY(w.commands()->run(QStringLiteral("notebook:toggle"))); }
    void configure(const QString &path)
    {
        writeFile(m_config, "{ \"notebook\": { \"path\": \"" + path.toUtf8() + "\" } }");
    }

private Q_SLOTS:
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        const QString root = QFileInfo(m_tmp->path()).canonicalFilePath();
        m_config = root + QStringLiteral("/config.json");
        m_project = root + QStringLiteral("/projet");
        m_notebook = root + QStringLiteral("/cahier");
        QVERIFY(QDir().mkpath(m_project));
        QVERIFY(QDir().mkpath(m_notebook));
        writeFile(m_project + QStringLiteral("/LISEZMOI.md"), "projet\n");
        writeFile(m_notebook + QStringLiteral("/Paul.md"), "note\n");
        configure(m_notebook);
    }

    void noteFermeePuisRouverteAussitot()
    {
        auto w = open();
        toggle(*w);
        const QString path = m_notebook + QStringLiteral("/Paul.md");
        EditorTabs *tabs = w->notebook()->tabs();
        tabs->openFile(path);
        QVERIFY(tabs->closeCurrentTab());
        EditorTab *again = tabs->openFile(path);   // l'ancien onglet n'est pas encore détruit
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        again->append(QStringLiteral("suite\n"));
        QVERIFY(w->notebook()->saver()->flush());   // toujours suivie, donc enregistrée
        QCOMPARE(readFile(path), QByteArray("note\nsuite\n"));
    }

    void demarreEnModeCode()
    {
        auto w = open();
        QVERIFY(!w->inNotebook());
        QVERIFY(!w->notebook());                       // rien de chargé
        QVERIFY(!QDir(m_notebook + QStringLiteral("/.inkwell")).exists());
    }

    // Cahier reçu d'ailleurs : son état ne doit pas mener à un fichier de l'utilisateur.
    void etatPiege_data()
    {
        QTest::addColumn<QString>("name");
        QTest::newRow("onglets") << QStringLiteral("sessions.json");
        QTest::newRow("index") << QStringLiteral("index.json");
        QTest::newRow("secours") << QStringLiteral("backups");
    }
    void etatPiege()
    {
        QFETCH(QString, name);
        const QString target = m_project + QStringLiteral("/precieux");
        writeFile(target, "à garder");
        QVERIFY(QDir().mkpath(m_notebook + QStringLiteral("/.inkwell")));
        QVERIFY(QFile::link(target, m_notebook + QStringLiteral("/.inkwell/") + name));
        auto w = open();
        toggle(*w);
        if (w->notebook()) {
            w->notebook()->tabs()->openFile(m_notebook + QStringLiteral("/Paul.md"));
            w->notebook()->saveAll();
        }
        QTest::qWait(300);
        QCOMPARE(readFile(target), QByteArray("à garder"));
        QVERIFY(!w->notebook());                       // refusé, avec un message
    }

    // Un tube nommé dans l'état bloquerait la lecture, donc l'éditeur.
    void etatAvecTube()
    {
        QVERIFY(QDir().mkpath(m_notebook + QStringLiteral("/.inkwell")));
        QCOMPARE(::mkfifo(QFile::encodeName(m_notebook + QStringLiteral("/.inkwell/sessions.json")).constData(), 0600), 0);
        auto w = open();
        toggle(*w);
        QVERIFY(!w->notebook());
    }

    // Copie de secours d'un fichier hors du cahier : le texte est rendu, sans titre, et
    // l'enregistrement automatique ne l'écrit pas dehors.
    void secoursHorsDuCahier_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<bool>("kept");
        QTest::newRow("absolu") << QStringLiteral("%1/projet/cible") << false;
        QTest::newRow("remonte") << QStringLiteral("%1/cahier/../projet/cible") << false;
        QTest::newRow("relatif") << QStringLiteral("cible-relative") << false;
        QTest::newRow("par un lien") << QStringLiteral("%1/cahier/dehors/cible") << false;
        QTest::newRow("dans le cahier") << QStringLiteral("%1/cahier/Nouvelle.md") << true;
    }
    void secoursHorsDuCahier()
    {
        QFETCH(QString, path);
        QFETCH(bool, kept);
        if (path.contains(QLatin1Char('%')))
            path = path.arg(QFileInfo(m_config).path());
        QVERIFY(QFile::link(m_project, m_notebook + QStringLiteral("/dehors")));
        const QString dir = m_notebook + QStringLiteral("/.inkwell/backups/x");
        QVERIFY(QDir().mkpath(dir));
        writeFile(dir + QStringLiteral("/1.json"),
                  QJsonDocument(QJsonObject{{QStringLiteral("path"), path}, {QStringLiteral("text"), QStringLiteral("perdu")}}).toJson());
        auto w = open();
        toggle(*w);
        QVERIFY(w->notebook());
        w->notebook()->recoveryBar()->primaryButton()->click();
        EditorTab *editor = w->notebook()->tabs()->currentEditor();
        QVERIFY(editor);
        QCOMPARE(editor->text(), QStringLiteral("perdu"));   // rien n'est jeté
        QCOMPARE(editor->isUntitled(), !kept);
        w->notebook()->saver()->flush();
        QCOMPARE(QFile::exists(path), kept);
    }

    void raccourciClavier()
    {
        auto w = open();
        w->openFile(m_project + QStringLiteral("/LISEZMOI.md"));
        w->show();
        w->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(w.get()));
        // Depuis l'éditeur, dans les deux sens.
        w->editorTabs()->currentEditor()->setFocus();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_N, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(w->inNotebook());
        w->notebook()->tabs()->openFile(m_notebook + QStringLiteral("/Paul.md"))->setFocus();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_N, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(!w->inNotebook());
        QCOMPARE(w->editorTabs()->currentEditor()->text(), QStringLiteral("projet\n"));
    }

    void deuxEspacesEtanches()
    {
        auto w = open();
        w->openProject(m_project);
        w->openFile(m_project + QStringLiteral("/LISEZMOI.md"));
        toggle(*w);
        QVERIFY(w->inNotebook());
        QCOMPARE(w->notebook()->tabs()->count(), 0);
        QCOMPARE(w->notebook()->fileTree()->rootPath(), m_notebook);
        // Un seul bouton ☰ : dans l'arbre, ou près des onglets quand il est caché.
        for (int i = 0; i < 2; ++i) {
            int shown = 0;
            for (const MenuButton *b : w->notebook()->findChildren<MenuButton *>())
                shown += b->isVisibleTo(w->notebook());
            QCOMPARE(shown, 1);
            w->commands()->run(QStringLiteral("tree-view:toggle"));
        }
        w->notebook()->tabs()->openFile(m_notebook + QStringLiteral("/Paul.md"));
        QVERIFY(w->windowTitle().contains(QStringLiteral("Paul.md")));
        QCOMPARE(w->editorStatus()->pathItem()->text(), QStringLiteral("Paul.md"));
        QCOMPARE(w->editorTabs()->count(), 1);         // le code n'a pas bougé

        toggle(*w);
        QVERIFY(!w->inNotebook());
        QCOMPARE(w->projectDir(), m_project);
        QVERIFY(w->windowTitle().contains(QStringLiteral("LISEZMOI.md")));
        QCOMPARE(w->editorStatus()->editor(), w->editorTabs()->currentEditor());
        NotebookSpace *space = w->notebook();
        toggle(*w);
        QCOMPARE(w->notebook(), space);                // retrouvé tel quel
        QCOMPARE(space->tabs()->count(), 1);
    }

    void commandesVersLEspaceAffiche()
    {
        auto w = open();
        w->openProject(m_project);
        w->openFile(m_project + QStringLiteral("/LISEZMOI.md"));
        toggle(*w);
        w->notebook()->tabs()->openFile(m_notebook + QStringLiteral("/Paul.md"));
        QVERIFY(w->commands()->run(QStringLiteral("find-and-replace:show")));
        QVERIFY(!w->notebook()->findBar()->isHidden());
        QVERIFY(w->findBar()->isHidden());
        w->notebook()->tabs()->currentEditor()->goTo(0);
        w->commands()->run(QStringLiteral("editor:delete-line"));
        QCOMPARE(w->editorTabs()->currentEditor()->text(), QStringLiteral("projet\n"));
        QCOMPARE(w->notebook()->tabs()->currentEditor()->text(), QString());
        // Sans objet dans le cahier.
        for (const char *id : {"terminal:toggle", "git:graph", "script:run", "ai:comment-selection",
                               "application:open-folder", "core:save-as", "linter:next-problem"})
            QVERIFY2(!w->commands()->run(QLatin1String(id)), id);
        QVERIFY(w->commands()->run(QStringLiteral("core:close")));
        QCOMPARE(w->notebook()->tabs()->count(), 0);
        QCOMPARE(w->editorTabs()->count(), 1);
        toggle(*w);
        QVERIFY(w->commands()->action(QStringLiteral("terminal:toggle"))->isEnabled());
    }

    void reecritureParLIa()
    {
        FakeAiServer server;
        const QString rewritten = QStringLiteral("# Paul\n\nUne note.\n");
        const QJsonObject message{{"role", "assistant"}, {"content", rewritten}};
        server.body = QJsonDocument(QJsonObject{{"choices", QJsonArray{QJsonObject{{"message", message}}}}})
                          .toJson(QJsonDocument::Compact);
        writeFile(m_config, "{ \"notebook\": { \"path\": \"" + m_notebook.toUtf8() + "\" },"
                            " \"ai\": { \"url\": \"" + server.url().toUtf8() + "\", \"model\": \"m\" } }");
        const QString path = m_notebook + QStringLiteral("/Paul.md");
        auto w = open();
        QAction *rewrite = w->commands()->action(QStringLiteral("notebook:ai-rewrite"));
        QVERIFY(!rewrite->isEnabled());   // mode code
        toggle(*w);
        NotebookSpace *space = w->notebook();
        EditorTab *note = space->tabs()->openFile(path);
        QVERIFY(rewrite->isEnabled());
        QVERIFY(space->markdownView() && !space->markdownView()->isHidden());

        QVERIFY(w->commands()->run(QStringLiteral("notebook:ai-rewrite")));
        AiProposalView *page = space->proposalView();
        QVERIFY(page && space->isRewriting());
        QVERIFY(space->markdownView()->isHidden());   // la page prend sa place
        QVERIFY(!rewrite->isEnabled());               // une à la fois
        QTRY_VERIFY_WITH_TIMEOUT(page->hasProposal(), 5000);
        QCOMPARE(page->proposalEditor()->text(), rewritten);
        QCOMPARE(note->text(), QStringLiteral("note\n"));   // rien sans validation
        QVERIFY(server.last().body.contains("Paul.md"));

        // Refusée : note intacte, aperçu revenu.
        Q_EMIT page->rejectRequested();
        QVERIFY(!space->isRewriting());
        QVERIFY(!space->markdownView()->isHidden());
        QCOMPARE(note->text(), QStringLiteral("note\n"));
        QVERIFY(rewrite->isEnabled());

        // Acceptée : remplacée en une action, enregistrée par le cahier.
        QVERIFY(w->commands()->run(QStringLiteral("notebook:ai-rewrite")));
        QTRY_VERIFY_WITH_TIMEOUT(page->hasProposal(), 5000);
        Q_EMIT page->acceptRequested();
        QVERIFY(!space->isRewriting());
        QCOMPARE(note->text(), rewritten);
        QVERIFY(space->saver()->flush());
        QCOMPARE(readFile(path), rewritten.toUtf8());
        note->undo();
        QCOMPARE(note->text(), QStringLiteral("note\n"));

        // Autre onglet pendant la proposition : elle est abandonnée.
        QVERIFY(w->commands()->run(QStringLiteral("notebook:ai-rewrite")));
        QTRY_VERIFY_WITH_TIMEOUT(page->hasProposal(), 5000);
        writeFile(m_notebook + QStringLiteral("/Autre.md"), "autre\n");
        space->tabs()->openFile(m_notebook + QStringLiteral("/Autre.md"));
        QVERIFY(!space->isRewriting());
        QVERIFY(!space->noteWriter()->hasProposal());
        QCOMPARE(note->text(), QStringLiteral("note\n"));

        // Résultats de recherche affichés : la page les remplace, sans rouvrir l'aperçu.
        space->search()->searchInFolder(m_notebook);
        auto *results = space->findChild<SearchResultsView *>();
        results->show();
        QVERIFY(w->commands()->run(QStringLiteral("notebook:ai-rewrite")));
        QVERIFY(space->isRewriting());
        QVERIFY(results->isHidden());
        QVERIFY(space->markdownView()->isHidden());
        w.reset();   // fenêtre fermée pendant la requête
    }

    void redactionParLIa()
    {
        FakeAiServer server;
        const QString drafted = QStringLiteral("---\ntype: contact\nmail: paul@exemple.fr\n---\n\n# Paul\n\nRencontré au salon.\n");
        const QJsonObject message{{"role", "assistant"}, {"content", drafted}};
        server.body = QJsonDocument(QJsonObject{{"choices", QJsonArray{QJsonObject{{"message", message}}}}})
                          .toJson(QJsonDocument::Compact);
        writeFile(m_config, "{ \"notebook\": { \"path\": \"" + m_notebook.toUtf8() + "\" },"
                            " \"ai\": { \"url\": \"" + server.url().toUtf8() + "\", \"model\": \"m\" } }");
        // Note faite à la main dans le dossier du modèle Contact, mail collé, sans en-tête.
        QVERIFY(QDir(m_notebook).mkpath(QStringLiteral("Contacts")));
        const QString pasted = QStringLiteral("Bonjour, vu au salon.\nPaul\npaul@exemple.fr\n");
        const QString path = m_notebook + QStringLiteral("/Contacts/Paul.md");
        writeFile(path, pasted.toUtf8());
        auto w = open();
        QAction *draft = w->commands()->action(QStringLiteral("notebook:ai-draft"));
        QVERIFY(!draft->isEnabled());   // mode code
        toggle(*w);
        NotebookSpace *space = w->notebook();
        EditorTab *note = space->tabs()->openFile(path);
        QVERIFY(draft->isEnabled());

        QVERIFY(w->commands()->run(QStringLiteral("notebook:ai-draft")));
        AiProposalView *page = space->proposalView();
        QVERIFY(page && space->isRewriting());
        QCOMPARE(page->title(), QStringLiteral("Rédaction"));
        QVERIFY(!draft->isEnabled());
        QVERIFY(!w->commands()->action(QStringLiteral("notebook:ai-rewrite"))->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(page->hasProposal(), 5000);
        QVERIFY(server.last().body.contains("Date du jour"));
        QVERIFY(server.last().body.contains("type: contact"));   // modèle trouvé par le dossier
        QCOMPARE(note->text(), pasted);   // rien sans validation

        Q_EMIT page->acceptRequested();
        QVERIFY(!space->isRewriting());
        QCOMPARE(note->text(), drafted);
        note->undo();
        QCOMPARE(note->text(), pasted);

        // Ni « type: » ni dossier d'un modèle : rien n'est envoyé.
        writeFile(m_notebook + QStringLiteral("/Vrac.md"), "texte\n");
        space->tabs()->openFile(m_notebook + QStringLiteral("/Vrac.md"));
        const int count = server.requestCount();
        QVERIFY(w->commands()->run(QStringLiteral("notebook:ai-draft")));
        QVERIFY(!space->isRewriting());
        QCOMPARE(server.requestCount(), count);
        QVERIFY(w->statusBar()->currentMessage().contains("pas de modèle"));
    }

    void enregistrementAutomatique()
    {
        auto w = open();
        w->openProject(m_project);
        w->openFile(m_project + QStringLiteral("/LISEZMOI.md"));
        w->editorTabs()->currentEditor()->append(QStringLiteral("x"));
        toggle(*w);
        const QString path = m_notebook + QStringLiteral("/Paul.md");
        EditorTab *note = w->notebook()->tabs()->openFile(path);
        note->append(QStringLiteral("suite"));
        QVERIFY(!w->isWindowModified());
        QTRY_COMPARE_WITH_TIMEOUT(readFile(path), QByteArray("note\nsuite"), 4000);
        QVERIFY(!note->isModified());
        // À la bascule, sans attendre ; jamais les fichiers du projet.
        note->append(QStringLiteral("!"));
        toggle(*w);
        QCOMPARE(readFile(path), QByteArray("note\nsuite!"));
        QCOMPARE(readFile(m_project + QStringLiteral("/LISEZMOI.md")), QByteArray("projet\n"));
        QVERIFY(w->editorTabs()->currentEditor()->isModified());
    }

    void jamaisParDessusUnChangementExterieur()
    {
        auto w = open();
        toggle(*w);
        const QString path = m_notebook + QStringLiteral("/Paul.md");
        EditorTab *note = w->notebook()->tabs()->openFile(path);
        note->append(QStringLiteral("mien"));
        writeFile(path, "ailleurs\n");
        QVERIFY(!w->notebook()->saveAll());            // avant même que le bandeau paraisse
        QCOMPARE(readFile(path), QByteArray("ailleurs\n"));
        QVERIFY(note->isModified());
        QTRY_COMPARE(note->diskState(), EditorTab::DiskState::Changed);
        // L'utilisateur garde sa version : l'enregistrement automatique reprend.
        note->setDiskState(EditorTab::DiskState::Synced);
        QVERIFY(w->notebook()->saveAll());
        QCOMPARE(readFile(path), QByteArray("note\nmien"));
    }

    void noteSupprimeeNonRecreee()
    {
        auto w = open();
        toggle(*w);
        const QString path = m_notebook + QStringLiteral("/Paul.md");
        EditorTab *note = w->notebook()->tabs()->openFile(path);
        QVERIFY(QFile::remove(path));
        note->append(QStringLiteral("x"));
        QVERIFY(!w->notebook()->saveAll());
        QVERIFY(!QFile::exists(path));
    }

    void sessionDansLeCahier()
    {
        {
            auto w = open();
            toggle(*w);
            w->notebook()->tabs()->openFile(m_notebook + QStringLiteral("/Paul.md"))->append(QStringLiteral("deux"));
            QVERIFY(w->close());
        }
        const QByteArray session = readFile(m_notebook + QStringLiteral("/.inkwell/sessions.json"));
        QVERIFY(session.contains("\"Paul.md\""));      // relatif : le cahier peut être déplacé
        QVERIFY(!session.contains(m_notebook.toUtf8()));
        // Rien du cahier dans l'état d'Inkwell.
        QVERIFY(!readFile(QFileInfo(m_config).absolutePath() + QStringLiteral("/state/sessions.json")).contains("Paul"));

        QVERIFY(QDir().rename(m_notebook, m_notebook + QStringLiteral("2")));
        configure(m_notebook + QStringLiteral("2"));
        auto w = open();
        toggle(*w);
        QCOMPARE(w->notebook()->tabs()->count(), 1);
        QCOMPARE(w->notebook()->tabs()->currentEditor()->text(), QStringLiteral("note\ndeux"));
    }

    void sessionPiegee()
    {
        // Session fabriquée : aucun fichier extérieur au cahier n'est ouvert.
        QVERIFY(QDir().mkpath(m_notebook + QStringLiteral("/.inkwell")));
        writeFile(m_notebook + QStringLiteral("/.inkwell/sessions.json"),
                  "{\"sessions\":[{\"project\":\"\",\"current\":0,\"files\":[{\"path\":\"../projet/LISEZMOI.md\"},"
                  "{\"path\":\"/etc/hostname\"}]}]}");
        auto w = open();
        toggle(*w);
        QCOMPARE(w->notebook()->tabs()->count(), 0);
    }

    void nouvelleNote()
    {
        auto w = open();
        toggle(*w);
        w->notebook()->setNoteAsker([](const QStringList &) { return NotebookSpace::NewNote{QStringLiteral("Idées"), {}}; });
        QVERIFY(w->commands()->run(QStringLiteral("application:new-file")));
        QVERIFY(QFile::exists(m_notebook + QStringLiteral("/Idées.md")));
        QCOMPARE(w->notebook()->tabs()->currentEditor()->language(), QStringLiteral("markdown"));
    }

    void dossierDemandeUneFois()
    {
        // Config d'avant le mode cahier, commentée : la section est ajoutée, le reste gardé.
        writeFile(m_config, "// à moi\n{\n  \"theme\": \"nord\" // froid\n}\n");
        auto w = open();
        int asked = 0;
        w->notebookLocator()->setFolderAsker([&] { ++asked; return QString(); });
        toggle(*w);
        QVERIFY(!w->inNotebook());                     // annulé
        w->notebookLocator()->setFolderAsker([&] { ++asked; return m_notebook; });
        toggle(*w);
        QVERIFY(w->inNotebook());
        QCOMPARE(asked, 2);
        QCOMPARE(w->config()->notebook().path, m_notebook);
        const QByteArray config = readFile(m_config);
        QVERIFY(config.contains("// à moi") && config.contains("// froid") && config.contains("\"nord\""));
        toggle(*w);
        toggle(*w);
        QCOMPARE(asked, 2);
    }

    void dossierACreer()
    {
        configure(m_notebook + QStringLiteral("/nouveau/ici"));
        auto w = open();
        w->notebookLocator()->setConfirmer([](const QString &) { return false; });
        toggle(*w);
        QVERIFY(!w->inNotebook());
        w->notebookLocator()->setConfirmer([](const QString &) { return true; });
        toggle(*w);
        QVERIFY(w->inNotebook());
    }

    void dossierProposeCreeSansRedemander()
    {
        writeFile(m_config, "{}");
        const QString dir = m_notebook + QStringLiteral("-neuf");
        auto w = open();
        w->notebookLocator()->setFolderAsker([&] { return dir; });
        w->notebookLocator()->setConfirmer([](const QString &) { return false; });
        toggle(*w);
        QVERIFY(w->inNotebook());
        QCOMPARE(w->notebook()->dir(), dir);
    }

    void dialogueDePremiereFois()
    {
        // Le vrai dialogue : annuler ne crée rien et reste en mode code.
        writeFile(m_config, "{}");
        auto w = open();
        bool seen = false;
        QTimer::singleShot(0, w.get(), [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            QVERIFY(box);
            seen = true;
            QCOMPARE(box->buttons().size(), 3);
            box->reject();
        });
        toggle(*w);
        QVERIFY(seen);
        QVERIFY(!w->inNotebook());
        QVERIFY(w->config()->notebook().path.isEmpty());
    }

    void dossiersRefuses()
    {
        QVERIFY(!NotebookLocator::folderError(QStringLiteral("/")).isEmpty());
        QVERIFY(!NotebookLocator::folderError(QDir::homePath()).isEmpty());
        QVERIFY(!NotebookLocator::folderError(QStringLiteral("cahier")).isEmpty());
        QVERIFY(!NotebookLocator::folderError(m_config).isEmpty());
        QVERIFY(NotebookLocator::folderError(m_notebook).isEmpty());
        configure(QStringLiteral("~/x"));
        Config config(m_config);
        QVERIFY(config.load());
        QCOMPARE(NotebookLocator(&config, nullptr).configured(), QDir::homePath() + QStringLiteral("/x"));
    }

    void autreDossierDansLaConfig()
    {
        auto w = open();
        toggle(*w);
        toggle(*w);
        configure(m_project);
        QVERIFY(w->config()->load());
        toggle(*w);
        QCOMPARE(w->notebook()->dir(), m_project);
    }

    void cahierOuvertCommeProjet()
    {
        auto w = open();
        w->restoreSession(m_notebook);
        QVERIFY(w->projectDir().isEmpty());
        QVERIFY(!w->notebookBar()->isHidden());
        w->notebookBar()->secondaryButton()->click();
        QCOMPARE(w->projectDir(), m_notebook);
        QVERIFY(w->notebookBar()->isHidden());

        auto other = open();
        other->openProject(m_notebook);
        other->notebookBar()->primaryButton()->click();
        QVERIFY(other->inNotebook());
        QVERIFY(other->projectDir().isEmpty());
    }

    void leCahierSuit()
    {
        auto a = open();
        toggle(*a);
        EditorTab *note = a->notebook()->tabs()->openFile(m_notebook + QStringLiteral("/Paul.md"));
        note->append(QStringLiteral("encore"));
        note->goTo(1, 3);
        auto b = open();
        b->openFile(m_project + QStringLiteral("/LISEZMOI.md"));
        QVERIFY(a->inNotebook());                      // lancer une fenêtre ne prend rien
        toggle(*b);
        QTRY_VERIFY(b->inNotebook());
        QVERIFY(!a->inNotebook() && !a->notebook());
        EditorTab *moved = b->notebook()->tabs()->currentEditor();
        QVERIFY(moved);
        QCOMPARE(moved->text(), QStringLiteral("note\nencore"));
        int line = 0, column = 0;
        moved->getCursorPosition(&line, &column);
        QCOMPARE(line, 1);
        QCOMPARE(column, 3);
        toggle(*b);                                    // resté derrière : toujours à b
        toggle(*a);
        QTRY_VERIFY(a->inNotebook());
        QVERIFY(!b->notebook());
        QVERIFY(b->close());
        QVERIFY(a->close());
        auto c = open();
        toggle(*c);
        QVERIFY(c->inNotebook());                      // rendu à la fermeture
    }

    void conflitGardeLeCahier()
    {
        const QString path = m_notebook + QStringLiteral("/Paul.md");
        auto a = open();
        toggle(*a);
        EditorTab *note = a->notebook()->tabs()->openFile(path);
        note->append(QStringLiteral("mien"));
        writeFile(path, "ailleurs\n");
        auto b = open();
        toggle(*b);
        QTRY_VERIFY(b->statusBar()->currentMessage().contains(QStringLiteral("garde le cahier")));
        QVERIFY(!b->inNotebook());
        QVERIFY(a->inNotebook());
        QVERIFY(note->isModified());
        QCOMPARE(readFile(path), QByteArray("ailleurs\n"));
    }

    void cahierReprisDOffice()
    {
        // La fenêtre était figée : une autre a pris le cahier. Au réveil, rien n'est écrit,
        // et le texte se retrouve dans les copies de secours.
        const QString path = m_notebook + QStringLiteral("/Paul.md");
        auto a = open();
        toggle(*a);
        a->notebook()->tabs()->openFile(path)->append(QStringLiteral("perdu ?"));
        {
            NotebookClaim thief;
            QVERIFY(thief.force(NotebookSpace::stateDir(m_notebook)));
            QVERIFY(!a->notebook()->saveAll());
            QTRY_VERIFY(!a->notebook());
            QVERIFY(!a->inNotebook());
            QCOMPARE(readFile(path), QByteArray("note\n"));
            QVERIFY(thief.isHeld());                   // pas défait par le réveil de l'autre
        }
        auto b = open();
        toggle(*b);
        QVERIFY(!b->notebook()->recoveryBar()->isHidden());
        b->notebook()->recoveryBar()->primaryButton()->click();
        QCOMPARE(b->notebook()->tabs()->currentEditor()->text(), QStringLiteral("note\nperdu ?"));
    }

    void themePropre()
    {
        auto w = open();
        const QColor code = QApplication::palette().color(QPalette::Window);
        toggle(*w);
        QCOMPARE(QApplication::palette().color(QPalette::Window),
                 Theme::byName(QStringLiteral("chocolat")).applicationPalette().color(QPalette::Window));
        QVERIFY(w->config()->load());                  // config relue : le thème reste celui du cahier
        QVERIFY(QApplication::palette().color(QPalette::Window) != code);
        toggle(*w);
        QCOMPARE(QApplication::palette().color(QPalette::Window), code);
    }

    void etatIgnoreParLaRecherche()
    {
        QVERIFY(QDir().mkpath(m_notebook + QStringLiteral("/.inkwell")));
        writeFile(m_notebook + QStringLiteral("/.inkwell/copie.md"), "note\n");
        QCOMPARE(FileSearch::collectFiles(m_notebook, nullptr, 100).size(), 1);
        auto w = open();
        toggle(*w);
        QVERIFY(!(w->notebook()->fileTree()->fileModel()->filter() & QDir::Hidden));
    }
};

QTEST_MAIN(TestNotebook)
#include "tst_notebook.moc"
