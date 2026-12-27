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
#include "opencode/AgentPage.h"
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
    QFile words(m_home + QStringLiteral("/mots.json"));   // absent en français
    if (words.open(QIODevice::ReadOnly))
        m_words = QJsonDocument::fromJson(words.readAll()).object();
}

QString Scene::word(const char *french) const
{
    return m_words.value(QLatin1String(french)).toString(QString::fromUtf8(french));
}

QStringList Scene::names()
{
    return {QStringLiteral("code-minuit"), QStringLiteral("code-papier"), QStringLiteral("code-braise"),
            QStringLiteral("code-vice"),  QStringLiteral("fichier"),     QStringLiteral("multi"),
            QStringLiteral("recherche"),  QStringLiteral("graphe"),      QStringLiteral("ncahier"),
            QStringLiteral("ndessin"),    QStringLiteral("ntableau"),    QStringLiteral("ntaches"),
            QStringLiteral("agents"),     QStringLiteral("agent-code")};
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
    const QString theme = m_name.startsWith(QLatin1String("code-")) ? m_name.mid(5) : QStringLiteral("minuit");
    QJsonObject config{
        {QStringLiteral("theme"), theme},
        {QStringLiteral("editor"), QJsonObject{{QStringLiteral("fontSize"), 11}}},
        {QStringLiteral("notebook"), QJsonObject{{QStringLiteral("path"), QString(m_home + word("/cahier"))}}}};
    if (m_name.startsWith(QLatin1String("agent"))) {
        config.insert(QStringLiteral("opencode"),
                      QJsonObject{{QStringLiteral("program"), QString(m_home + QStringLiteral("/faux-opencode"))},
                                  {QStringLiteral("folders"), QJsonObject{{word("revue-puis-correction"),
                                                                           QJsonArray{QString(QStringLiteral("~/") + word("meteo")), QString(QStringLiteral("~") + word("/cahier"))}}}}});
    }
    QFile file(m_home + QStringLiteral("/config.json"));
    return file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(config).toJson()) > 0;
}

bool Scene::openProject(MainWindow &window)
{
    const QString project = m_home + QLatin1Char('/') + word("meteo");
    window.openProject(project);
    const QString sources = project + QLatin1Char('/') + word("meteo") + QLatin1Char('/');
    window.openFile(project + QStringLiteral("/README.md"));
    window.openFile(sources + word("station.py"));
    window.openFile(sources + word("rapport.py"));
    QTest::qWait(kLong);
    expand(window.fileTree(), {word("meteo")});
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
    if (m_name == QLatin1String("agent-code"))
        return openAgentPage(window);
    if (m_name == QLatin1String("fichier")) {
        if (!run(window, "fuzzy-finder:toggle-file-finder"))
            return false;
        QTest::qWait(kLong);
        type(word("rap"));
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
        fields.at(0)->setText(word("releve"));
        QTest::keyClick(fields.at(0), Qt::Key_Return);
        QTest::qWait(kLong);
        fields.at(1)->setFocus();
        type(word("mesure"));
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
        if (entry.name == word("revue-puis-correction"))
            Q_EMIT space->tree()->opened(QString(entry.path));
    }
    if (!space->panel()->agent())
        return false;
    QTest::qWait(kShort);
    space->panel()->runButton(0)->click();
    QTest::qWait(kLong);
    return space->runs()->runningCount() == 1;
}

bool Scene::openAgentPage(MainWindow &window)
{
    if (!run(window, "agent:toggle"))
        return false;
    QTest::qWait(kShort);
    window.agentPage()->runButton()->click();
    QTest::qWait(kLong);
    return window.findChild<AgentRuns *>()->runningCount() == 1;
}

bool Scene::openNotebook(MainWindow &window)
{
    if (!run(window, "notebook:toggle"))
        return false;
    QTest::qWait(kLong);
    NotebookSpace *notebook = window.notebook();
    if (!notebook)
        return false;
    expand(notebook->fileTree(), {word("Contacts"), word("Jardin")});
    const QString folder = m_home + word("/cahier");
    const bool drawing = m_name == QLatin1String("ndessin");
    notebook->tabs()->openFile(folder + word("/Contacts/Amina Diallo.md"));
    notebook->tabs()->openFile(folder + word("/Jardin/Potager.md"));
    if (drawing)
        notebook->tabs()->openFile(folder + word("/Jardin/plan.excalidraw"));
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
