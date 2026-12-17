#include "Robot.h"

#include "Measures.h"

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "app/MemoryTrimmer.h"
#include "app/SearchController.h"
#include "draw/DrawCanvas.h"
#include "draw/DrawPage.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "notebook/DrawingTab.h"
#include "notebook/NotebookSpace.h"
#include "notebook/NoteIndex.h"
#include "notebook/NoteTableView.h"
#include "project/FileSearch.h"
#include "project/ProjectIndex.h"
#include "terminal/TerminalPanel.h"
#include "ui/CommandPalette.h"
#include "ui/FileFinder.h"
#include "ui/FindBar.h"
#include "ui/GitChangesView.h"

#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPointer>
#include <QRandomGenerator>
#include <QTableView>
#include <QTreeWidget>

#include <cstdio>

namespace {

const QStringList Code{QStringLiteral("def calcul_total(compte, client):\n    valeur = compte + client\n    return valeur\n"),
                       QStringLiteral("for i in range(10):\n    print(i, config)\n"),
                       QStringLiteral("resultat = lecture(fichier)  # cache\n")};

// Suite fixe : deux lancements font la même chose.
int random(int limit)
{
    static QRandomGenerator generator(7);
    return static_cast<int>(generator.bounded(limit));
}

void key(QWidget *target, int code, Qt::KeyboardModifiers modifiers = {}, const QString &text = {})
{
    QKeyEvent press(QEvent::KeyPress, code, modifiers, text);
    QCoreApplication::sendEvent(target, &press);
    QKeyEvent release(QEvent::KeyRelease, code, modifiers, text);
    QCoreApplication::sendEvent(target, &release);
}

void typeCharacter(QWidget *target, QChar c)
{
    if (c == QLatin1Char('\n'))
        key(target, Qt::Key_Return, {}, QStringLiteral("\r"));
    else
        key(target, c.toUpper().unicode(), {}, QString(c));
}

void append(const QString &path, const QByteArray &text)
{
    QFile file(path);
    if (file.open(QIODevice::Append))
        file.write(text);
}

} // namespace

Robot::Robot(const QString &root, const QString &project)
    : m_root(root)
    , m_project(root + QLatin1Char('/') + project)
    , m_name(project)
    , m_measures(Measures::instance())
{
    m_measures.act(QStringLiteral("démarrage"), [this] {
        m_window = std::make_unique<MainWindow>();
        m_window->resize(1920, 1050);
        m_window->openProject(m_project);
        m_window->show();
        m_window->activateWindow();
    });
    m_window->editorTabs()->setCloseAsker([](EditorTab *) { return EditorTabs::CloseChoice::Discard; });
    m_window->search()->setReplaceConfirm([](int, int) { return true; });
    m_measures.rest(1500);
    m_measures.sample(QStringLiteral("départ"), m_window.get());
}

Robot::~Robot() = default;

EditorTab *Robot::editor() const
{
    return m_window->editorTabs()->currentEditor();
}

void Robot::command(const char *id)
{
    const QString name = QString::fromLatin1(id);
    m_measures.act(name, [&] { m_window->commands()->run(name); });
}

void Robot::type(const QString &label, QWidget *target, const QString &text, int pause)
{
    const QPointer<QWidget> alive(target);
    for (const QChar c : text) {
        if (!alive)
            return;
        m_measures.act(label, [&] { typeCharacter(target, c); });
        if (pause > 0)
            m_measures.rest(pause);
    }
}

void Robot::closeTabs()
{
    EditorTabs *tabs = m_window->editorTabs();
    for (int left = tabs->count(); left > 0; --left)
        m_measures.act(QStringLiteral("fermer un onglet"), [&] { tabs->closeTab(0); });
}

QString Robot::randomFile() const
{
    const int i = random(30000);
    const QDir dir(m_project + QStringLiteral("/mod%1/sous%2").arg(i / 1000, 2, 10, QLatin1Char('0')).arg((i / 50) % 20, 2, 10, QLatin1Char('0')));
    return dir.filePath(dir.entryList({QStringLiteral("f%1.*").arg(i, 5, 10, QLatin1Char('0'))}).value(0));
}

QString Robot::workFile(int index) const
{
    const QStringList suffixes{QStringLiteral("py"), QStringLiteral("cpp"), QStringLiteral("sh")};
    return m_project + QStringLiteral("/travail/t%1.%2").arg(index, 2, 10, QLatin1Char('0')).arg(suffixes.at(index % 3));
}

QString Robot::note(int index) const
{
    const QStringList folders{QStringLiteral("contacts"), QStringLiteral("projets"), QStringLiteral("reunions")};
    return m_root + QStringLiteral("/cahier/%1/Note %2.md").arg(folders.at(index % 3)).arg(index, 5, 10, QLatin1Char('0'));
}

// --- Journée en accéléré --------------------------------------------------------

void Robot::work(double minutes, bool notebook)
{
    for (int cycle = 1; Measures::now() < minutes * 60000; ++cycle) {
        for (int i = 0; i < 12; ++i)
            m_measures.act(QStringLiteral("ouvrir un fichier"), [&] { m_window->openFile(randomFile()); });
        for (int i = 0; i < 40; ++i)
            m_measures.act(QStringLiteral("changer d'onglet"), [&] {
                m_window->editorTabs()->setCurrentIndex(random(m_window->editorTabs()->count()));
            });
        editFiles();
        navigate();
        searchProject();
        if (cycle % 2 == 0)
            changeFilesOutside();
        useGit();
        previewMarkdown();
        if (cycle % 2 == 1)
            useTerminal();
        if (notebook)
            useNotebook(cycle);
        m_measures.sample(QStringLiteral("cycle %1").arg(cycle), m_window.get());
        closeTabs();
        m_measures.rest(1000);
    }
    m_measures.rest(MemoryTrimmer::Delay + 500);
    m_measures.sample(QStringLiteral("tout fermé"), m_window.get());

    m_measures.requireP99(QStringLiteral("frappe"), 30);
    m_measures.requireP99(QStringLiteral("défiler"), 30);
    m_measures.requireP99(QStringLiteral("changer d'onglet"), 60);
    m_measures.requireP99(QStringLiteral("ouvrir un fichier"), 120);
    m_measures.requireP99(QStringLiteral("ctrl-p (30000 fichiers)"), 60);
    m_measures.requireP99(QStringLiteral("frappe dans une note"), 60);
    m_measures.require(Measures::residentMb() < 300, QStringLiteral("plus de 300 Mo une fois tout fermé"));
}

void Robot::editFiles()
{
    for (int file = 0; file < 4; ++file) {
        m_measures.act(QStringLiteral("ouvrir 2000 lignes"), [&] { m_window->openFile(workFile(random(39))); });
        editor()->goTo(random(editor()->lines()));
        key(editor(), Qt::Key_End);
        for (int i = 0; i < 4; ++i) {
            type(QStringLiteral("frappe"), editor(), QLatin1Char('\n') + Code.at(random(3)));
            m_measures.rest(150);
        }
        for (int i = 0; i < 30; ++i)
            m_measures.act(QStringLiteral("effacer"), [&] { key(editor(), Qt::Key_Backspace); });
        for (int i = 0; i < 20; ++i)
            command("core:undo");
        for (int i = 0; i < 10; ++i)
            command("core:redo");
        for (const char *id : {"editor:duplicate-lines", "editor:move-line-up", "editor:toggle-line-comments", "editor:delete-line"})
            command(id);
        for (int i = 0; i < 8; ++i)
            command("find-and-replace:select-next");
        type(QStringLiteral("frappe multicurseur"), editor(), QStringLiteral("abc"));
        command("core:undo");
        key(editor(), Qt::Key_Escape);
        for (int i = 0; i < 40; ++i)
            m_measures.act(QStringLiteral("défiler"), [&] { key(editor(), i % 20 < 10 ? Qt::Key_PageDown : Qt::Key_PageUp); });
        command("core:save");
    }
    command("find-and-replace:show");
    type(QStringLiteral("recherche dans le fichier"), m_window->findBar()->findField(), QStringLiteral("client"));
    for (int i = 0; i < 20; ++i)
        m_measures.act(QStringLiteral("occurrence suivante"), [&] { m_window->findBar()->findNext(); });
    m_window->findBar()->closeBar();
}

void Robot::navigate()
{
    command("fuzzy-finder:toggle-file-finder");
    m_measures.until(QStringLiteral("index du projet"), [&] {
        return m_window->projectIndex()->isReady() && !m_window->projectIndex()->isRunning();
    });
    FileFinder *finder = m_window->fileFinder();
    finder->field()->clear();
    type(QStringLiteral("ctrl-p (30000 fichiers)"), finder->field(), QStringLiteral("mod1f1%1").arg(random(999)));
    m_measures.act(QStringLiteral("ctrl-p : ouvrir"), [&] { finder->acceptCurrent(); });
    command("command-palette:toggle");
    type(QStringLiteral("palette"), m_window->commandPalette()->field(), QStringLiteral("enre"));
    m_window->commandPalette()->dismiss();
}

void Robot::searchProject()
{
    const QStringList patterns{QStringLiteral("facture_total"), QStringLiteral("clientHandler"), QStringLiteral("import os")};
    m_measures.act(QStringLiteral("recherche projet : lancer"), [&] {
        m_window->search()->searchInFolder(m_project);
        m_window->findBar()->setPattern(patterns.at(random(3)));
        m_window->search()->runFolderSearch();
    });
    m_measures.until(QStringLiteral("recherche projet : fin"), [&] { return !m_window->search()->fileSearch()->isRunning(); });
    m_window->search()->closeResults();
    m_window->findBar()->closeBar();
}

void Robot::changeFilesOutside()
{
    m_measures.act(QStringLiteral("300 fichiers changés dehors"), [&] {
        for (int i = 0; i < 300; ++i)
            append(i < 12 ? workFile(i) : randomFile(), "# dehors\n");
    });
    m_measures.rest(1500);
}

void Robot::useGit()
{
    command("git:changes");
    m_measures.rest(700);
    for (int i = 0; i < 10; ++i)
        m_measures.act(QStringLiteral("différences suivantes"), [&] { key(m_window->gitChanges()->list(), Qt::Key_Down); });
    m_measures.rest(200);
    command("git:changes");
    command("git:graph");
    m_measures.rest(600);
    command("git:graph");
}

void Robot::previewMarkdown()
{
    m_window->openFile(m_project + QStringLiteral("/travail/LISEZMOI.md"));
    command("markdown-preview:toggle");
    editor()->goTo(random(editor()->lines()));
    type(QStringLiteral("frappe, aperçu de 4000 lignes"), editor(), QStringLiteral("\nTexte **gras** et `code`.\n"), 5);
    m_measures.rest(500);
    command("markdown-preview:toggle");
}

void Robot::useTerminal()
{
    command("terminal:toggle");
    m_measures.rest(500);
    m_window->terminalPanel()->run(QStringLiteral("seq 1 100000"));
    m_measures.rest(2000);
    command("terminal:toggle");
}

void Robot::useNotebook(int cycle)
{
    command("notebook:toggle");
    // Une autre fenêtre peut le reprendre à tout moment.
    const auto here = [this] { return m_window->inNotebook() && m_window->notebook(); };
    // Refusé si la fenêtre qui le tient a une liste ou une question ouverte : redemandé, comme
    // le ferait quelqu'un.
    double asked = Measures::now();
    if (!m_measures.until(QStringLiteral("cahier affiché"), [&] {
            if (!here() && Measures::now() - asked > 4000) {
                asked = Measures::now();
                m_window->commands()->run(QStringLiteral("notebook:toggle"));
            }
            return here();
        }, 90000))
        return;
    m_measures.until(QStringLiteral("index du cahier"), [&] { return !here() || m_window->notebook()->noteIndex()->isReady(); });
    // D'abord : des notes laissées par une fenêtre à qui on a repris le cahier s'accumuleraient.
    for (int left = here() ? m_window->notebook()->tabs()->count() : 0; left > 0 && here(); --left)
        m_measures.act(QStringLiteral("fermer une note"), [&] { m_window->notebook()->tabs()->closeTab(0); });
    for (int i = 0; i < 4 && here(); ++i) {
        m_measures.act(QStringLiteral("ouvrir une note"), [&] { m_window->notebook()->tabs()->openFile(note(random(10000))); });
        if (!here() || !m_window->notebook()->textEditor())
            break;
        const QPointer<EditorTab> tab = m_window->notebook()->textEditor();
        type(QStringLiteral("frappe dans une note"), tab, QStringLiteral("\nUn texte avec [[Note 01"));
        if (tab)
            key(tab, Qt::Key_Escape);
        if (tab)
            type(QStringLiteral("frappe dans une note"), tab, QStringLiteral("\nsuite de la note #tag\n"));
        m_measures.rest(1200);   // enregistrement automatique
    }
    if (here()) {
        command("notebook:backlinks");
        command("notebook:backlinks");
    }
    if (here())
        command("notebook:table");
    if (here() && m_window->notebook()->isTableShown()) {
        type(QStringLiteral("filtre du tableau"), m_window->notebook()->table()->filter(), QStringLiteral("ouvert"));
        m_measures.act(QStringLiteral("tri du tableau"), [&] {
            if (here())
                m_window->notebook()->table()->table()->sortByColumn(1 + random(3), Qt::AscendingOrder);
        });
        if (here())
            command("notebook:table");
    }
    if (here())
        draw(m_root + QStringLiteral("/cahier/dessin-%1-%2.excalidraw").arg(m_name).arg(cycle / 10));
    if (m_window->inNotebook())
        command("notebook:toggle");
}

void Robot::draw(const QString &path)
{
    if (!QFile::exists(path))
        append(path, "{\"type\":\"excalidraw\",\"version\":2,\"elements\":[]}");
    m_measures.act(QStringLiteral("ouvrir un dessin"), [&] { m_window->notebook()->tabs()->openFile(path); });
    const DrawingTab *drawing = m_window->notebook() ? DrawingTab::of(m_window->notebook()->tabs()->currentEditor()) : nullptr;
    if (!drawing)
        return;
    const QPointer<DrawCanvas> canvas = drawing->page()->canvas();
    for (int stroke = 0; stroke < 25 && canvas; ++stroke) {
        canvas->setTool(stroke % 3 ? DrawCanvas::Tool::Pencil : DrawCanvas::Tool::Rectangle);
        QPointF point(50 + random(900), 50 + random(500));
        const auto mouse = [&](QEvent::Type type, Qt::MouseButton button, Qt::MouseButtons buttons) {
            if (!canvas)
                return;
            QMouseEvent event(type, point, canvas->mapToGlobal(point), button, buttons, {});
            QCoreApplication::sendEvent(canvas, &event);
        };
        mouse(QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        for (int i = 0; i < 25; ++i) {
            point += QPointF(random(17) - 6, random(13) - 5);
            m_measures.act(QStringLiteral("trait de dessin"), [&] { mouse(QEvent::MouseMove, Qt::NoButton, Qt::LeftButton); });
        }
        mouse(QEvent::MouseButtonRelease, Qt::LeftButton, {});
    }
    m_measures.rest(1500);
}

// --- Repos et rythme humain -----------------------------------------------------

void Robot::idle(double minutes)
{
    for (int i = 0; i < 25; ++i)
        m_window->openFile(workFile(i));
    command("terminal:toggle");
    m_measures.rest(4000);
    m_measures.sample(QStringLiteral("25 onglets"), m_window.get());

    const auto share = [&](const QString &tag, const std::function<void()> &action) {
        const double cpu = Measures::cpuSeconds();
        const double start = Measures::now();
        action();
        m_measures.sample(tag, m_window.get());
        return 100 * (Measures::cpuSeconds() - cpu) / ((Measures::now() - start) / 1000);
    };
    const double resting = share(QStringLiteral("repos"), [&] { m_measures.rest(static_cast<int>(minutes * 30000)); });
    const double typing = share(QStringLiteral("rythme humain"), [&] {
        const double end = Measures::now() + minutes * 30000;
        while (Measures::now() < end)
            type(QStringLiteral("frappe humaine"), editor(), Code.at(random(3)), 120);
    });
    m_measures.require(resting < 2, QStringLiteral("repos : %1 % d'un cœur").arg(resting, 0, 'f', 1));
    m_measures.require(typing < 15, QStringLiteral("rythme humain : %1 % d'un cœur").arg(typing, 0, 'f', 1));
    m_measures.require(Measures::residentMb() < 120, QStringLiteral("plus de 120 Mo avec 25 onglets"));
    m_measures.requireP99(QStringLiteral("frappe humaine"), 40);
}

// --- Extrêmes -------------------------------------------------------------------

void Robot::extremes()
{
    const double before = Measures::residentMb();
    for (const char *name : {"dixmille.py", "vingtmille.cpp", "enorme.py", "journal.log"}) {
        const QString file = QString::fromLatin1(name);
        const auto label = [&](const char *action) { return file + QStringLiteral(" : ") + QString::fromUtf8(action); };
        m_measures.act(label("ouvrir"), [&] { m_window->openFile(m_project + QStringLiteral("/gros/") + file); });
        m_measures.rest(2500);
        editor()->goTo(editor()->lines() / 2);
        type(label("frappe"), editor(), QStringLiteral("\ncompte = valeur + client\n").repeated(3), 25);
        for (int i = 0; i < 40; ++i)
            m_measures.act(label("page"), [&] { key(editor(), Qt::Key_PageDown); });
        m_measures.sample(file, m_window.get());
        closeTabs();
    }
    longLines();
    for (int i = 0; i < 200; ++i)
        m_measures.act(QStringLiteral("200 onglets : ouvrir"), [&] { m_window->openFile(randomFile()); });
    m_window->openFile(workFile(0));
    m_measures.rest(2000);
    type(QStringLiteral("200 onglets : frappe"), editor(), Code.join(QString()).repeated(3), 10);
    m_measures.sample(QStringLiteral("200 onglets"), m_window.get());
    closeTabs();
    m_measures.rest(MemoryTrimmer::Delay + 500);
    m_measures.sample(QStringLiteral("tout fermé"), m_window.get());

    m_measures.requireP99(QStringLiteral("enorme.py : frappe"), 80);
    m_measures.requireP99(QStringLiteral("200 onglets : frappe"), 40);
    m_measures.requireP99(QStringLiteral("une ligne de 200 Ko : frappe"), 50);
    m_measures.requireP99(QStringLiteral("une ligne de 1000 Ko : frappe"), 250);
    m_measures.require(Measures::residentMb() - before < 60, QStringLiteral("mémoire non rendue après fermeture"));
}

void Robot::longLines()
{
    for (const int kilobytes : {50, 200, 1000}) {
        QByteArray text;
        for (int i = 0; text.size() < kilobytes * 1024; ++i)
            text += "{\"compte" + QByteArray::number(i % 50) + "\": " + QByteArray::number(i * 7919LL % 1000003) + ", \"t\": \"valeur\"}, ";
        const QString path = m_project + QStringLiteral("/gros/ligne%1.json").arg(kilobytes);
        QFile::remove(path);
        append(path, text);
        m_window->openFile(path);
        type(QStringLiteral("une ligne de %1 Ko : frappe").arg(kilobytes), editor(), QStringLiteral("compte = 12"));
        closeTabs();
    }
}

// --- Fuites ---------------------------------------------------------------------

void Robot::repeat(const QString &label, int times, const std::function<void()> &action)
{
    // Premières séries : caches bornés (images, polices) qui se remplissent. Une fuite, elle,
    // grossit encore autant à la dernière.
    constexpr int Rounds = 6;
    double growth = 0;
    for (int round = 0; round < Rounds; ++round) {
        const double heap = Measures::heapMb();
        for (int i = 0; i < times; ++i)
            m_measures.act(label, action);
        m_measures.rest(500);
        growth = (Measures::heapMb() - heap) * 1024 / times;
    }
    std::printf("FUITE %-26s %+6.1f Ko par fois\n", qPrintable(label), growth);
    m_measures.require(growth < 3, QStringLiteral("fuite possible : %1, %2 Ko par fois").arg(label).arg(growth, 0, 'f', 1));
}

void Robot::leaks()
{
    EditorTabs *tabs = m_window->editorTabs();
    repeat(QStringLiteral("ouvrir, fermer un fichier"), 60, [&] {
        m_window->openFile(workFile(random(39)));
        QCoreApplication::processEvents();
        tabs->closeCurrentTab();
    });
    m_window->openFile(workFile(0));
    repeat(QStringLiteral("taper, annuler"), 50, [&] {
        typeCharacter(editor(), QLatin1Char('x'));
        m_window->commands()->run(QStringLiteral("core:undo"));
    });
    repeat(QStringLiteral("recherche projet"), 8, [&] { searchProject(); });
    repeat(QStringLiteral("git"), 5, [&] { useGit(); });
    m_window->openFile(m_project + QStringLiteral("/travail/LISEZMOI.md"));
    repeat(QStringLiteral("aperçu Markdown"), 8, [&] {
        m_window->commands()->run(QStringLiteral("markdown-preview:toggle"));
        m_measures.rest(50);
        m_window->commands()->run(QStringLiteral("markdown-preview:toggle"));
    });
    m_window->commands()->run(QStringLiteral("notebook:toggle"));
    if (!m_measures.until(QStringLiteral("index du cahier"), [&] {
            return m_window->notebook() && m_window->notebook()->noteIndex()->isReady();
        }))
        return;
    EditorTabs *notes = m_window->notebook()->tabs();
    repeat(QStringLiteral("ouvrir, fermer une note"), 40, [&] {
        notes->openFile(note(random(500)));
        m_measures.rest(20);
        notes->closeCurrentTab();
    });
    const QString drawing = m_root + QStringLiteral("/cahier/fuite.excalidraw");
    draw(drawing);
    notes->closeCurrentTab();
    repeat(QStringLiteral("ouvrir, fermer un dessin"), 60, [&] {
        notes->openFile(drawing);
        m_measures.rest(10);
        notes->closeCurrentTab();
    });
}
