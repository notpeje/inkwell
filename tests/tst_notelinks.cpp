// Liens [[note]] : lecture, résolution, index et cache, renommage, éditeur, aperçu.

#include "app/CommandRegistry.h"
#include "app/FileActions.h"
#include "app/MainWindow.h"
#include "app/SearchController.h"
#include "draw/DrawImage.h"
#include "editor/Autocomplete.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "notebook/BacklinkFinder.h"
#include "notebook/DrawingTab.h"
#include "notebook/NotebookSpace.h"
#include "notebook/NoteIndex.h"
#include "notebook/NoteLinks.h"
#include "notebook/WikiLinks.h"
#include "project/FileTree.h"
#include "ui/MarkdownBrowser.h"
#include "ui/MarkdownView.h"

#include <QAbstractButton>
#include <QAction>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class TestNoteLinks : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;
    QString m_root, m_dir;

    void write(const QString &name, const QByteArray &data)
    {
        const QString path = m_dir + QLatin1Char('/') + name;
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    QString read(const QString &name) const
    {
        QFile f(m_dir + QLatin1Char('/') + name);
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QStringLiteral("<absent>");
    }
    std::unique_ptr<NoteIndex> index()
    {
        auto index = std::make_unique<NoteIndex>(m_dir, m_dir + QStringLiteral("/.inkwell/index.json"), QStringLiteral("Modèles"));
        index->ensureReady();
        return index;
    }
    std::unique_ptr<MainWindow> open()
    {
        auto window = std::make_unique<MainWindow>(m_root + QStringLiteral("/config.json"));
        window->show();
        window->commands()->run(QStringLiteral("notebook:toggle"));
        return window;
    }
    EditorTab *openNote(MainWindow &w, const QString &name)
    {
        return w.notebook()->tabs()->openFile(m_dir + QLatin1Char('/') + name);
    }
    static NoteLinks *links(EditorTab *editor) { return editor->findChild<NoteLinks *>(); }
    static void rename(MainWindow &w, const QString &path, const QString &name)
    {
        w.notebook()->fileActions()->setNameAsker([name](const QString &, const QString &) { return name; });
        Q_EMIT w.notebook()->fileTree()->renameRequested(path);
    }

private Q_SLOTS:
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        m_root = QFileInfo(m_tmp->path()).canonicalFilePath();
        m_dir = m_root + QStringLiteral("/cahier");
        QVERIFY(QDir().mkpath(m_dir));
        QFile config(m_root + QStringLiteral("/config.json"));
        QVERIFY(config.open(QIODevice::WriteOnly));
        config.write("{\"notebook\": {\"path\": \"" + m_dir.toUtf8() + "\"}}");
    }

    void lecture()
    {
        const QString text = QStringLiteral("é [[Paul]] ![[a/b.excalidraw|300]] [[ Dr. X #Titre | lui ]] [[#ici]]\n"
                                            "`[[non]]` [[]] [[a\nb]]\n```\n[[non]]\n```\n~~~ {.x}\n[[non]]\n```\n~~~\n[[fin]]");
        const auto links = WikiLinks::parse(text);
        QCOMPARE(links.size(), 5);
        QCOMPARE(links[0].target, QStringLiteral("Paul"));
        QCOMPARE(text.mid(links[0].start, links[0].length), QStringLiteral("[[Paul]]"));
        QVERIFY(links[1].embed);
        QCOMPARE(links[1].label, QStringLiteral("300"));
        QCOMPARE(links[2].target, QStringLiteral("Dr. X"));
        QCOMPARE(links[2].heading, QStringLiteral("Titre"));
        QCOMPARE(links[2].label, QStringLiteral("lui"));
        QCOMPARE(links[3].heading, QStringLiteral("ici"));
        QCOMPARE(links[4].target, QStringLiteral("fin"));
        QCOMPARE(WikiLinks::retarget(text, {{QStringLiteral("Dr. X"), QStringLiteral("Y")}, {QStringLiteral("non"), QStringLiteral("Z")}}),
                 QString(text).replace(QStringLiteral(" Dr. X "), QStringLiteral("Y")));
    }

    void proprietesEtTags()
    {
        const auto c = WikiLinks::read(QStringLiteral(
            "---\r\ntype: contact\r\ntéléphone: \"06 01\"\r\nsite: https://a.b/c\r\ntags: [ami, 'lyon']\r\nvu:\r\n  - 2024\r\n  - 2025\r\nvide:\r\nprojet: \"[[Maison]]\"\r\n---\r\n"
            "# Titre\r\n#famille et (#à/faire) pas#ça #12 `#code`\r\n"));
        QCOMPARE(c.tags, (QStringList{QStringLiteral("ami"), QStringLiteral("lyon"), QStringLiteral("famille"), QStringLiteral("à/faire")}));
        QCOMPARE(c.targets, QStringList{QStringLiteral("Maison")});
        QHash<QString, QString> p;
        for (const auto &[k, v] : c.properties)
            p.insert(k, v);
        QCOMPARE(p.value(QStringLiteral("type")), QStringLiteral("contact"));
        QCOMPARE(p.value(QStringLiteral("téléphone")), QStringLiteral("06 01"));
        QCOMPARE(p.value(QStringLiteral("site")), QStringLiteral("https://a.b/c"));
        QCOMPARE(p.value(QStringLiteral("vu")), QStringLiteral("2024, 2025"));
        QVERIFY(p.contains(QStringLiteral("vide")));
        QCOMPARE(p.value(QStringLiteral("projet")), QStringLiteral("[[Maison]]"));
    }

    void resolution()
    {
        write(QStringLiteral("Paul.md"), "");
        write(QStringLiteral("Contacts/Paul.md"), "");
        write(QStringLiteral("Contacts/Dr. Martin.md"), "[[Paul]]");
        write(QStringLiteral("Contacts/Amis/Léa.md"), "");
        write(QStringLiteral("Notes/plan.excalidraw"), "");
        write(QStringLiteral("Modèles/Contact.md"), "[[Paul]]");
        const auto i = index();
        const auto to = [&](const char *target, const char *from) { return i->resolve(QString::fromUtf8(target), QString::fromUtf8(from)); };
        QCOMPARE(to("paul", "Notes/x.md"), QStringLiteral("Paul.md"));
        QCOMPARE(to("Paul", "Contacts/x.md"), QStringLiteral("Contacts/Paul.md"));   // voisin d'abord
        QCOMPARE(to("/Paul", "Contacts/x.md"), QStringLiteral("Paul.md"));
        QCOMPARE(to("Dr. Martin", ""), QStringLiteral("Contacts/Dr. Martin.md"));
        QCOMPARE(to("Amis/Léa", ""), QStringLiteral("Contacts/Amis/Léa.md"));
        QCOMPARE(to("plan.excalidraw", ""), QStringLiteral("Notes/plan.excalidraw"));
        QVERIFY(to("Contact", "").isEmpty());
        QVERIFY(to("../config.json", "").isEmpty());
        QCOMPARE(i->linkText(QStringLiteral("Contacts/Amis/Léa.md")), QStringLiteral("Léa"));
        QCOMPARE(i->linkText(QStringLiteral("Contacts/Paul.md")), QStringLiteral("Contacts/Paul"));
        QCOMPARE(i->linkText(QStringLiteral("Paul.md")), QStringLiteral("/Paul"));
        QCOMPARE(i->backlinks(QStringLiteral("Contacts/Paul.md")), QStringList{QStringLiteral("Contacts/Dr. Martin.md")});
    }

    void cacheEtTacheDeFond()
    {
        write(QStringLiteral("a.md"), "[[b]] #x");
        write(QStringLiteral("b.md"), "");
        const QString cache = m_dir + QStringLiteral("/.inkwell/index.json");
        QVERIFY(QDir().mkpath(m_dir + QStringLiteral("/.inkwell")));
        for (int round = 0; round < 2; ++round) {
            NoteIndex i(m_dir, cache, QStringLiteral("Modèles"));
            QSignalSpy updated(&i, &NoteIndex::updated);
            i.refresh();
            QVERIFY(updated.wait(3000));
            QCOMPARE(i.backlinks(QStringLiteral("b.md")), QStringList{QStringLiteral("a.md")});
            QCOMPARE(i.tags(), QStringList{QStringLiteral("x")});
            if (round == 0) {
                write(QStringLiteral("c.md"), "[[b]]");
                i.refresh();
                write(QStringLiteral("d.md"), "[[b]]");
                i.refresh();                             // pendant le parcours : refait
                QTRY_COMPARE(i.backlinks(QStringLiteral("b.md")).size(), 3);
                QVERIFY(QFile::remove(m_dir + QStringLiteral("/c.md")) && QFile::remove(m_dir + QStringLiteral("/d.md")));
            }
        }
        QCOMPARE(QFile::permissions(cache) & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
        write(QStringLiteral(".inkwell/index.json"), "abîmé");   // refait
        QCOMPARE(index()->backlinks(QStringLiteral("b.md")).size(), 1);
    }

    void renommer()
    {
        write(QStringLiteral("Contacts/Paul.md"), "# Paul\n");
        write(QStringLiteral("Contacts/Jean.md"), "# Jean\n");
        write(QStringLiteral("ouverte.md"), "avec [[Paul|lui]] et [[Contacts/Paul#Titre]]\n");
        write(QStringLiteral("fermee.md"), "\xEF\xBB\xBF" "vu [[paul]]\r\n`[[Paul]]` [[Jean]]\r\n");
        write(QStringLiteral("latin.md"), "\xe9 [[Paul]]\n");
        auto w = open();
        EditorTab *note = openNote(*w, QStringLiteral("ouverte.md"));
        rename(*w, m_dir + QStringLiteral("/Contacts/Paul.md"), QStringLiteral("Paul Durand.md"));
        QCOMPARE(note->text(), QStringLiteral("avec [[Paul Durand|lui]] et [[Paul Durand#Titre]]\n"));
        QCOMPARE(read(QStringLiteral("fermee.md")).remove(QChar(0xFEFF)), QStringLiteral("vu [[Paul Durand]]\r\n`[[Paul]]` [[Jean]]\r\n"));
        QFile latin(m_dir + QStringLiteral("/latin.md"));
        QVERIFY(latin.open(QIODevice::ReadOnly) && latin.readAll().startsWith('\xe9'));
        // Dossier renommé : le nom seul suffit encore, rien à réécrire.
        const QString before = read(QStringLiteral("fermee.md"));
        rename(*w, m_dir + QStringLiteral("/Contacts"), QStringLiteral("Gens"));
        QCOMPARE(read(QStringLiteral("fermee.md")), before);
        QCOMPARE(w->notebook()->noteIndex()->backlinks(QStringLiteral("Gens/Paul Durand.md")).size(), 2);
        // Un nouveau venu du même nom ne détourne pas les liens existants.
        write(QStringLiteral("autre.md"), "# autre\n");
        w->notebook()->noteIndex()->updateFile(m_dir + QStringLiteral("/autre.md"));
        rename(*w, m_dir + QStringLiteral("/autre.md"), QStringLiteral("Jean.md"));
        QVERIFY(read(QStringLiteral("fermee.md")).contains(QStringLiteral("[[Gens/Jean]]")));
    }

    void suivreEtCreer()
    {
        write(QStringLiteral("Notes/a.md"), "[[b]] [[Nouveau]] [[Contacts/Zoé]] [[../../dehors]] [[c#Deux]] [[photo.png]]\n");
        write(QStringLiteral("b.md"), "");
        write(QStringLiteral("c.md"), "# Un\n\n\n## Deux\n");
        auto w = open();
        EditorTabs *tabs = w->notebook()->tabs();
        const auto follow = [&](const char *target) {
            EditorTab *note = openNote(*w, QStringLiteral("Notes/a.md"));
            note->setCursorPosition(0, int(note->text().indexOf(QString::fromUtf8(target))) + 1);
            w->commands()->run(QStringLiteral("notebook:follow-link"));
            return tabs->currentEditor()->filePath().mid(m_dir.size() + 1);
        };
        QCOMPARE(follow("b]]"), QStringLiteral("b.md"));
        QCOMPARE(follow("Nouveau"), QStringLiteral("Notes/Nouveau.md"));
        QCOMPARE(read(QStringLiteral("Notes/Nouveau.md")), QStringLiteral("# Nouveau\n\n"));
        QCOMPARE(follow("Contacts"), QStringLiteral("Contacts/Zoé.md"));
        QCOMPARE(follow("c#Deux"), QStringLiteral("c.md"));
        int line = 0, column = 0;
        tabs->currentEditor()->getCursorPosition(&line, &column);
        QCOMPARE(line, 3);
        QCOMPARE(follow("photo"), QStringLiteral("Notes/a.md"));
        w->notebook()->disconnect(w.get());                // pas de dialogue d'erreur
        QCOMPARE(follow("dehors"), QStringLiteral("Notes/a.md"));
        QVERIFY(!QFile::exists(m_root + QStringLiteral("/dehors.md")) && !QFile::exists(m_dir + QStringLiteral("/../../dehors.md")));
    }

    void ctrlClicEtCouleur()
    {
        write(QStringLiteral("a.md"), "éé [[b]] [[absente]] mot\n");
        write(QStringLiteral("b.md"), "");
        auto w = open();
        EditorTab *note = openNote(*w, QStringLiteral("a.md"));
        w->notebook()->noteIndex()->ensureReady();
        links(note)->refresh();
        const auto has = [note](int indicator, const char *text) {
            const long at = long(note->text().toUtf8().indexOf(text));
            return note->SendScintilla(QsciScintillaBase::SCI_INDICATORVALUEAT, static_cast<unsigned long>(indicator), at) != 0;
        };
        QVERIFY(has(NoteLinks::LinkIndicator, "[[b") && !has(NoteLinks::MissingIndicator, "[[b"));
        QVERIFY(has(NoteLinks::MissingIndicator, "absente"));
        QVERIFY(!has(NoteLinks::LinkIndicator, "mot"));
        const auto click = [note](const char *text) {
            const long at = long(note->text().toUtf8().indexOf(text)) + 1;
            const QPoint p(int(note->SendScintilla(QsciScintillaBase::SCI_POINTXFROMPOSITION, 0UL, at)) + 1,
                           int(note->SendScintilla(QsciScintillaBase::SCI_POINTYFROMPOSITION, 0UL, at)) + 4);
            QTest::mouseClick(note->viewport(), Qt::LeftButton, Qt::ControlModifier, p);
        };
        click("mot");                                      // ailleurs : curseur ajouté
        QTest::qWait(20);
        QCOMPARE(w->notebook()->tabs()->count(), 1);
        click("b]]");
        QTRY_COMPARE(w->notebook()->tabs()->count(), 2);
        QVERIFY(w->notebook()->tabs()->currentEditor()->filePath().endsWith(QStringLiteral("/b.md")));
    }

    void completion()
    {
        write(QStringLiteral("a.md"), "");
        write(QStringLiteral("Contacts/Dr. Martin.md"), "#famille");
        write(QStringLiteral("Contacts/Martine.md"), "");
        write(QStringLiteral("plan.excalidraw"), "");
        auto w = open();
        EditorTab *note = openNote(*w, QStringLiteral("a.md"));
        w->notebook()->noteIndex()->ensureReady();
        note->setFocus();
        const auto type = [note](const char *text) {
            note->setText(QString());
            QTest::keyClicks(note, QString::fromUtf8(text));
        };
        type("[[dr. m");                                   // espace et point compris
        QVERIFY(note->isListActive());
        QTest::keyClick(note, Qt::Key_Tab);
        QCOMPARE(note->text(), QStringLiteral("[[Dr. Martin]]"));
        type("![[");
        QVERIFY(note->isListActive());
        QTest::keyClick(note, Qt::Key_Tab);
        QCOMPARE(note->text(), QStringLiteral("![[plan.excalidraw]]"));
        type("![[Tach");                                    // la liste de tâches ne s'insère pas
        QVERIFY(!note->isListActive());
        type("[[Tach");
        QVERIFY(!note->isListActive());
        type("#fa");
        QVERIFY(note->isListActive());
        QTest::keyClick(note, Qt::Key_Tab);
        QCOMPARE(note->text(), QStringLiteral("#famille"));
        type("# fa");
        QVERIFY(!note->isListActive());
    }

    void retroliens()
    {
        write(QStringLiteral("a.md"), "rien\nvoir [[b]] et [[b]]\n");
        write(QStringLiteral("b.md"), "");
        auto w = open();
        openNote(*w, QStringLiteral("b.md"));
        QVERIFY(w->commands()->run(QStringLiteral("notebook:backlinks")));
        BacklinkFinder *finder = w->notebook()->backlinkFinder();
        QVERIFY(finder && finder->isOpen());
        QCOMPARE(finder->rowCount(), 1);
        QCOMPARE(finder->items().first().detail, QStringLiteral("voir [[b]] et [[b]]"));
        finder->acceptCurrent();
        int line = 0, column = 0;
        w->notebook()->tabs()->currentEditor()->getCursorPosition(&line, &column);
        QCOMPARE(line, 1);
        QVERIFY(w->commands()->run(QStringLiteral("notebook:toggle")));
        QVERIFY(!w->commands()->run(QStringLiteral("notebook:backlinks")));   // grisée en mode code
    }

    void apercu()
    {
        QVERIFY(QFile::copy(QStringLiteral(IK_TEST_DATA "/echantillon.excalidraw"), m_dir + QStringLiteral("/Mon plan.excalidraw")));
        write(QStringLiteral("Contacts/Léa_B.md"), "");
        write(QStringLiteral("a.md"), "[[Léa_B]] [[Léa_B|*elle*]] `[[Léa_B]]` [[absente]]\n\n![[Mon plan.excalidraw|200]]\n");
        const auto i = index();
        const QString md = WikiLinks::toMarkdown(read(QStringLiteral("a.md")),
                                                 [&](const QString &t) { return i->resolve(t, QStringLiteral("a.md")); });
        QVERIFY(md.contains(QStringLiteral("[Léa\\_B](/Contacts/L%C3%A9a_B.md)")));
        QVERIFY(md.contains(QStringLiteral("[\\*elle\\*](")));
        QVERIFY(md.contains(QStringLiteral("`[[Léa_B]]`")));
        QVERIFY(md.contains(QStringLiteral("![Mon plan.excalidraw](/Mon%20plan.excalidraw#w=200)")));

        const QImage image = DrawImage::render(m_dir + QStringLiteral("/Mon plan.excalidraw"), 200, 500, true, Qt::black);
        QCOMPARE(image.width(), 200);
        QVERIFY(DrawImage::render(m_dir + QStringLiteral("/a.md"), 0, 500, true, Qt::black).isNull());

        auto w = open();
        w->notebook()->noteIndex()->ensureReady();
        openNote(*w, QStringLiteral("a.md"));
        QVERIFY(!w->notebook()->markdownView()->isHidden());   // ouvert sans rien demander
        MarkdownBrowser *browser = w->notebook()->markdownView()->browser();
        QVERIFY(browser->toPlainText().contains(QStringLiteral("Léa_B *elle* [[Léa_B]] absente")));
        const QVariant shown = browser->loadResource(QTextDocument::ImageResource, QUrl(QStringLiteral("/Mon%20plan.excalidraw#w=200")));
        QCOMPARE(shown.value<QImage>().width(), 200);
        Q_EMIT browser->anchorClicked(QUrl(QStringLiteral("/Contacts/L%C3%A9a_B.md")));
        QVERIFY(w->notebook()->tabs()->currentEditor()->filePath().endsWith(QStringLiteral("Léa_B.md")));
    }

    void apercuToujoursOuvert()
    {
        write(QStringLiteral("a.md"), "# Un");
        write(QStringLiteral("b.md"), "# Deux");
        QVERIFY(QFile::copy(QStringLiteral(IK_TEST_DATA "/echantillon.excalidraw"), m_dir + QStringLiteral("/plan.excalidraw")));
        auto w = open();
        QVERIFY(!w->notebook()->markdownView());       // pas de note : pas d'aperçu
        openNote(*w, QStringLiteral("a.md"));
        MarkdownView *view = w->notebook()->markdownView();
        QVERIFY(view && view->isVisible());
        QCOMPARE(view->browser()->toPlainText(), QStringLiteral("Un"));
        QTRY_VERIFY(w->notebook()->tabs()->width() > view->width());   // l'éditeur garde la plus grande part
        openNote(*w, QStringLiteral("b.md"));
        QCOMPARE(view->browser()->toPlainText(), QStringLiteral("Deux"));
        // Dessin : toute la place ; retour à la note : même largeur qu'avant.
        auto *splitter = qobject_cast<QSplitter *>(view->parentWidget());
        QList<int> sizes = splitter->sizes();
        sizes[0] += 60;
        sizes[splitter->indexOf(view)] -= 60;
        splitter->setSizes(sizes);
        const int width = view->width();
        openNote(*w, QStringLiteral("plan.excalidraw"));
        QVERIFY(view->isHidden());
        openNote(*w, QStringLiteral("b.md"));
        QVERIFY(!view->isHidden());
        QTRY_COMPARE(view->width(), width);
        // Les résultats prennent sa place, puis la rendent.
        Q_EMIT w->notebook()->search()->resultsShown();
        QVERIFY(view->isHidden());
        w->notebook()->search()->closeResults();
        QVERIFY(!view->isHidden());
        QCOMPARE(view->browser()->toPlainText(), QStringLiteral("Deux"));
        // Ni raccourci, ni échap, ni croix pour le fermer.
        QVERIFY(!w->commands()->run(QStringLiteral("markdown-preview:toggle")));
        QTest::keyClick(view->browser(), Qt::Key_Escape);
        QVERIFY(!view->isHidden());
        for (const QAbstractButton *button : view->findChildren<QAbstractButton *>())
            QVERIFY(!button->isVisible());
        while (w->notebook()->tabs()->count() > 0)
            QVERIFY(w->notebook()->tabs()->closeTab(0));
        QVERIFY(view->isHidden());
    }

    void insererUnDessin()
    {
        write(QStringLiteral("Notes/a.md"), "avant après");
        auto w = open();
        EditorTab *note = openNote(*w, QStringLiteral("Notes/a.md"));
        note->setCursorPosition(0, 6);
        w->notebook()->fileActions()->setNameAsker([](const QString &, const QString &) { return QStringLiteral("Croquis v1.2"); });
        QVERIFY(w->commands()->run(QStringLiteral("notebook:insert-drawing")));
        QCOMPARE(note->text(), QStringLiteral("avant ![[Croquis v1.2.excalidraw]]après"));
        QVERIFY(QFile::exists(m_dir + QStringLiteral("/Notes/Croquis v1.2.excalidraw")));
        QVERIFY(DrawingTab::of(w->notebook()->tabs()->currentEditor()));
    }

    void grandCahier()
    {
        constexpr int Count = 5000;
        for (int d = 0; d < 50; ++d)
            QVERIFY(QDir().mkpath(m_dir + QStringLiteral("/d%1").arg(d)));
        for (int n = 0; n < Count; ++n) {
            QFile f(m_dir + QStringLiteral("/d%1/note %2.md").arg(n % 50).arg(n));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("---\ntype: contact\nville: Lyon\n---\n# Note\n" + QByteArray("du texte #tag, encore du texte. ").repeated(60)
                    + QStringLiteral("\n[[note %1]] [[note %2]] [[note 7]]\n").arg((n + 1) % Count).arg((n * 7) % Count).toUtf8());
        }
        QVERIFY(QDir().mkpath(m_dir + QStringLiteral("/.inkwell")));
        QElapsedTimer clock;
        const QString cache = m_dir + QStringLiteral("/.inkwell/index.json");
        const auto build = [&](const char *what) {
            NoteIndex i(m_dir, cache, QStringLiteral("Modèles"));
            QSignalSpy updated(&i, &NoteIndex::updated);
            clock.start();
            i.refresh();
            QVERIFY(updated.wait(30000));
            qInfo("%s : %lld ms (tâche de fond)", what, clock.elapsed());
            QCOMPARE(i.notes().size(), Count);
        };
        build("premier index");
        build("depuis le cache");
        const auto i = index();
        clock.start();
        QCOMPARE(i->backlinks(QStringLiteral("d7/note 7.md")).size(), Count);
        qInfo("rétroliens : %lld ms", clock.elapsed());
        clock.start();
        const auto changes = i->rename(QStringLiteral("d8/note 8.md"), QStringLiteral("d8/autre.md"));
        qInfo("renommage : %lld ms", clock.elapsed());
        QVERIFY(changes.size() >= 1 && changes.size() <= 3);
        QVERIFY(clock.elapsed() < 2000);
    }

    void rienDEcritSansLeVerrou()
    {
        // Cahier repris par une autre fenêtre : un renommage n'y touche plus les notes.
        write(QStringLiteral("Cible.md"), "cible\n");
        write(QStringLiteral("Source.md"), "voir [[Cible]]\n");
        auto w = open();
        w->notebook()->setGuard([] { return false; });
        w->notebook()->disconnect(w.get());   // pas de dialogue
        QSignalSpy errors(w->notebook(), &NotebookSpace::errorOccurred);
        rename(*w, m_dir + QStringLiteral("/Cible.md"), QStringLiteral("Autre.md"));
        QCOMPARE(errors.size(), 1);
        QVERIFY(read(QStringLiteral("Autre.md")) != QStringLiteral("<absent>"));
        QCOMPARE(read(QStringLiteral("Source.md")), QStringLiteral("voir [[Cible]]\n"));
    }
};

QTEST_MAIN(TestNoteLinks)
#include "tst_notelinks.moc"
