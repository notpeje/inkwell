#include "Scene.h"

#include "PaletteReducer.h"

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "notebook/NotebookSpace.h"
#include "notebook/TodoPage.h"
#include "notebook/TodoTab.h"
#include "project/FileTree.h"
#include "opencode/AgentPanel.h"
#include "opencode/AgentRuns.h"
#include "opencode/AgentSpace.h"
#include "opencode/AgentTree.h"
#include "ui/FindBar.h"
#include "ui/MemoryIndicator.h"

#include <QApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QTest>
#include <QToolButton>

#include <cstdio>

namespace {

// Délais larges : git, l'index et la coloration répondent hors du fil principal.
constexpr int kShort = 500;
constexpr int kLong = 1500;

void type(const QString &text)
{
    QTest::keyClicks(QApplication::focusWidget(), text);
}

} // namespace

Scene::Scene(QString name, QString home)
    : m_name(std::move(name)), m_home(std::move(home))
{
}

QStringList Scene::names()
{
    return {QStringLiteral("code-encre"), QStringLiteral("code-papier"), QStringLiteral("code-braise"),
            QStringLiteral("code-vice"),  QStringLiteral("fichier"),     QStringLiteral("multi"),
            QStringLiteral("recherche"),  QStringLiteral("graphe"),      QStringLiteral("ncahier"),
            QStringLiteral("ndessin"),    QStringLiteral("ntableau"),    QStringLiteral("ntaches"),
            QStringLiteral("agents")};
}

QImage Scene::play()
{
    if (!writeConfig())
        return {};
    MainWindow window(m_home + QStringLiteral("/config.json"));
    window.resize(1200, 740);
    window.show();
    const bool ready = m_name.startsWith(QLatin1Char('n')) ? openNotebook(window) : openProject(window);
    return ready ? grab(window) : QImage();
}

bool Scene::writeConfig() const
{
    const QString theme = m_name.startsWith(QLatin1String("code-")) ? m_name.mid(5) : QStringLiteral("encre");
    QJsonObject config{
        {QStringLiteral("theme"), theme},
        {QStringLiteral("editor"), QJsonObject{{QStringLiteral("fontSize"), 11}}},
        {QStringLiteral("notebook"), QJsonObject{{QStringLiteral("path"), QString(m_home + QStringLiteral("/cahier"))}}}};
    if (m_name == QLatin1String("agents")) {
        config.insert(QStringLiteral("opencode"),
                      QJsonObject{{QStringLiteral("program"), QString(m_home + QStringLiteral("/opencode/faux-opencode"))},
                                  {QStringLiteral("folders"), QJsonObject{{QStringLiteral("audit-puis-correction"),
                                                                           QJsonArray{QStringLiteral("~/meteo"), QStringLiteral("~/cahier")}}}}});
    }
    QFile file(m_home + QStringLiteral("/config.json"));
    return file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(config).toJson()) > 0;
}

bool Scene::openProject(MainWindow &window)
{
    const QString project = m_home + QStringLiteral("/meteo");
    window.openProject(project);
    for (const char *file : {"/README.md", "/meteo/station.py", "/meteo/rapport.py"})
        window.openFile(project + QLatin1String(file));
    QTest::qWait(kLong);
    expand(window.fileTree(), {QStringLiteral("meteo")});
    EditorTab *editor = window.editorTabs()->currentEditor();
    if (!editor)
        return false;

    if (m_name.startsWith(QLatin1String("code-"))) {
        if (!run(window, "terminal:toggle"))
            return false;
        QTest::qWait(kLong);
        editor->setFocus();
        if (!run(window, "script:run"))
            return false;
        QTest::qWait(kLong);
        editor->goTo(12, 0);
        return true;
    }
    if (m_name == QLatin1String("agents"))
        return openAgents(window);
    if (m_name == QLatin1String("fichier")) {
        if (!run(window, "fuzzy-finder:toggle-file-finder"))
            return false;
        QTest::qWait(kLong);
        type(QStringLiteral("rap"));
        return true;
    }
    if (m_name == QLatin1String("multi")) {
        editor->goTo(13, 21);
        for (int i = 0; i < 4; ++i) {
            if (!run(window, "find-and-replace:select-next"))
                return false;
        }
        return true;
    }
    if (m_name == QLatin1String("recherche")) {
        if (!run(window, "project-find:show"))
            return false;
        QTest::qWait(kShort);
        const auto fields = window.findBar()->findChildren<QLineEdit *>();
        if (fields.size() < 2)
            return false;
        fields.at(0)->setText(QStringLiteral("releve"));
        QTest::keyClick(fields.at(0), Qt::Key_Return);
        QTest::qWait(kLong);
        fields.at(1)->setFocus();
        type(QStringLiteral("mesure"));
        return true;
    }
    if (m_name == QLatin1String("graphe")) {
        if (!run(window, "git:graph"))
            return false;
        QTest::qWait(kLong);
        for (int i = 0; i < 4; ++i)
            QTest::keyClick(QApplication::focusWidget(), Qt::Key_Down);
        return true;
    }
    return false;
}

bool Scene::openAgents(MainWindow &window)
{
    if (!run(window, "app:agents"))
        return false;
    AgentSpace *space = window.agentSpace();
    for (const AgentCatalog::Entry &entry : space->entries()) {
        if (entry.name == QLatin1String("audit-puis-correction"))
            Q_EMIT space->tree()->opened(QString(entry.path));
    }
    if (!space->panel()->agent())
        return false;
    QTest::qWait(kShort);
    space->panel()->runButton(0)->click();
    QTest::qWait(kLong);
    return space->runs()->runningCount() == 1;
}

bool Scene::openNotebook(MainWindow &window)
{
    if (!run(window, "notebook:toggle"))
        return false;
    QTest::qWait(kLong);
    NotebookSpace *notebook = window.notebook();
    if (!notebook)
        return false;
    expand(notebook->fileTree(), {QStringLiteral("Contacts"), QStringLiteral("Jardin")});
    const QString folder = m_home + QStringLiteral("/cahier");
    const bool drawing = m_name == QLatin1String("ndessin");
    notebook->tabs()->openFile(folder + QStringLiteral("/Contacts/Amina Diallo.md"));
    notebook->tabs()->openFile(folder + QStringLiteral("/Jardin/Potager.md"));
    if (drawing)
        notebook->tabs()->openFile(folder + QStringLiteral("/Jardin/plan.excalidraw"));
    QTest::qWait(kLong);
    if (drawing)
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_1, Qt::ControlModifier);   // montrer tout
    if (m_name == QLatin1String("ntaches")) {   // liste de tâches, faites dépliées
        if (!run(window, "notebook:todo"))
            return false;
        QTest::qWait(kLong);
        TodoTab *todo = TodoTab::of(notebook->tabs()->currentEditor());
        if (!todo)
            return false;
        todo->page()->doneToggle()->setChecked(true);
        QTest::qWait(kLong);
        return true;
    }
    return m_name != QLatin1String("ntableau") || run(window, "notebook:table");
}

bool Scene::run(MainWindow &window, const char *command)
{
    if (window.commands()->run(QLatin1String(command)))
        return true;
    std::fprintf(stderr, "%s : commande refusée, %s\n", qPrintable(m_name), command);
    return false;
}

void Scene::expand(QTreeView *tree, const QStringList &folders)
{
    const QModelIndex root = tree->rootIndex();
    for (int row = 0; row < tree->model()->rowCount(root); ++row) {
        const QModelIndex index = tree->model()->index(row, 0, root);
        if (folders.contains(index.data().toString()))
            tree->expand(index);
    }
    QTest::qWait(kShort);
}

// La mémoire affichée change à chaque prise : effacée avant de réduire l'image, pour que deux
// captures du même écran soient identiques.
QImage Scene::grab(MainWindow &window) const
{
    QTest::qWait(kLong);
    for (MemoryIndicator *indicator : window.findChildren<MemoryIndicator *>()) {
        indicator->hide();
    }
    QTest::qWait(kShort);
    return PaletteReducer::reduce(window.grab().toImage());
}
