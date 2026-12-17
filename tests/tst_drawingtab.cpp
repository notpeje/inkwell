// Dessins dans le cahier : page posée sur l'onglet, enregistrement, commandes, protection du
// JSON caché dessous.

#include "app/CommandRegistry.h"
#include "app/FileActions.h"
#include "app/MainWindow.h"
#include "draw/DrawCanvas.h"
#include "draw/DrawPage.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "notebook/DrawingTab.h"
#include "notebook/NotebookSpace.h"
#include "project/FileSearch.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QTest>

#include <atomic>
#include <memory>

using Tool = DrawCanvas::Tool;

class TestDrawingTab : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;
    std::unique_ptr<MainWindow> m_window;
    QString m_dir, m_path;

    static void writeFile(const QString &path, const QByteArray &data)
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    static QByteArray readFile(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    EditorTabs *tabs() { return m_window->notebook()->tabs(); }
    DrawingTab *drawing() { return DrawingTab::of(tabs()->currentEditor()); }
    DrawCanvas *canvas() { return drawing()->page()->canvas(); }
    qsizetype count() { return canvas()->scene().elements().size(); }
    bool run(const char *id) { return m_window->commands()->run(QLatin1String(id)); }
    void rectangle(QPoint from = {60, 60}, QPoint to = {200, 160})
    {
        canvas()->setTool(Tool::Rectangle);
        QTest::mousePress(canvas(), Qt::LeftButton, {}, from);
        QTest::mouseMove(canvas(), (from + to) / 2);
        QMouseEvent move(QEvent::MouseMove, to, canvas()->mapToGlobal(to), Qt::NoButton, Qt::LeftButton, {});
        QCoreApplication::sendEvent(canvas(), &move);
        QTest::mouseRelease(canvas(), Qt::LeftButton, {}, to);
    }

private Q_SLOTS:
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        const QString root = QFileInfo(m_tmp->path()).canonicalFilePath();
        m_dir = root + QStringLiteral("/cahier");
        QVERIFY(QDir().mkpath(m_dir));
        m_path = m_dir + QStringLiteral("/plan.excalidraw");
        QVERIFY(QFile::copy(QStringLiteral(IK_TEST_DATA "/echantillon.excalidraw"), m_path));
        writeFile(root + QStringLiteral("/config.json"), "{\"notebook\": {\"path\": \"" + m_dir.toUtf8() + "\"}}");
        m_window = std::make_unique<MainWindow>(root + QStringLiteral("/config.json"));
        m_window->show();
        m_window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
        QVERIFY(run("notebook:toggle"));
    }
    void cleanup() { m_window.reset(); }

    void ouvreSansReecrire()
    {
        const QByteArray before = readFile(m_path);
        tabs()->openFile(m_path);
        QVERIFY(drawing() && drawing()->isActive());
        QVERIFY(count() > 0);
        QCOMPARE(drawing()->page()->geometry(), tabs()->currentEditor()->rect());
        QCOMPARE(QApplication::focusWidget(), canvas());
        m_window->resize(700, 300);                      // texte plus haut que la fenêtre
        QTest::qWait(50);
        QVERIFY(!tabs()->currentEditor()->verticalScrollBar()->isVisible());
        QVERIFY(m_window->notebook()->saveAll());
        QTest::qWait(DrawingTab::Delay * 2);
        QVERIFY(!tabs()->currentEditor()->isModified());
        QCOMPARE(readFile(m_path), before);
    }

    void resteDuTexteEnModeCode()
    {
        QVERIFY(run("notebook:toggle"));
        m_window->openFile(m_path);
        QVERIFY(!DrawingTab::of(m_window->editorTabs()->currentEditor()));
    }

    void enregistreToutSeul()
    {
        tabs()->openFile(m_path);
        const qsizetype n = count();
        rectangle();
        QCOMPARE(count(), n + 1);
        QTRY_VERIFY_WITH_TIMEOUT(readFile(m_path) == canvas()->scene().toJson(), 4000);
        // Fermé aussitôt après un geste : rien de perdu.
        rectangle({80, 200}, {180, 260});
        const QByteArray json = canvas()->scene().toJson();
        QVERIFY(tabs()->closeCurrentTab());
        QCOMPARE(readFile(m_path), json);
    }

    void commandesVersLeDessin()
    {
        tabs()->openFile(m_path);
        const qsizetype n = count();
        rectangle();
        QVERIFY(run("core:undo"));
        QCOMPARE(count(), n);
        QVERIFY(run("core:redo"));
        QCOMPARE(count(), n + 1);
        canvas()->setSelection({canvas()->scene().elements().last().id});
        QVERIFY(run("find-and-replace:select-next"));    // ctrl-d : dupliquer
        QCOMPARE(count(), n + 2);
        QVERIFY(m_window->notebook()->saveAll());
        // Commandes de texte : sans effet sur le JSON caché.
        const QString text = tabs()->currentEditor()->text();
        for (const char *id : {"editor:delete-line", "editor:join-lines", "editor:toggle-line-comments",
                               "line-ending-selector:convert-to-CRLF", "snippets:available", "core:select-all"})
            run(id);
        QCOMPARE(tabs()->currentEditor()->text(), text);
        QVERIFY(!m_window->notebook()->textEditor());
    }

    void touches()
    {
        tabs()->openFile(m_path);
        const QString text = tabs()->currentEditor()->text();
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_R);
        QCOMPARE(canvas()->tool(), Tool::Rectangle);
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
        QCOMPARE(canvas()->tool(), Tool::Select);
        // Une touche sans rôle ne va pas s'écrire dans le texte dessous.
        for (const Qt::Key key : {Qt::Key_Z, Qt::Key_Return, Qt::Key_Tab, Qt::Key_Space, Qt::Key_PageDown})
            QTest::keyClick(canvas(), key);
        QCOMPARE(tabs()->currentEditor()->text(), text);
        // Suppr. efface la sélection.
        rectangle();
        const qsizetype n = count();
        canvas()->setFocus();
        canvas()->setSelection({canvas()->scene().elements().last().id});
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Delete);
        QCOMPARE(count(), n - 1);
    }

    void saisieDeTexte()
    {
        tabs()->openFile(m_path);
        canvas()->setTool(Tool::Text);
        QTest::mouseClick(canvas(), Qt::LeftButton, {}, {300, 40});
        QVERIFY(canvas()->isEditingText());
        for (const char c : {'r', 'v', 'e'})             // des lettres, pas des outils
            QTest::keyClick(QApplication::focusWidget(), c);
        QVERIFY(canvas()->isEditingText());
        QVERIFY(m_window->notebook()->saveAll());        // bascule ou fermeture en pleine saisie
        QVERIFY(readFile(m_path).contains("\"rve\""));
    }

    void changeSurLeDisque()
    {
        tabs()->openFile(m_path);
        writeFile(m_path, "{\"type\": \"excalidraw\", \"version\": 2, \"elements\": []}");
        QTRY_COMPARE_WITH_TIMEOUT(count(), 0, 5000);
        QVERIFY(!tabs()->currentEditor()->isModified());
    }

    void illisible()
    {
        writeFile(m_path, "{ pas un dessin");
        tabs()->openFile(m_path);
        QVERIFY(drawing() && !drawing()->isActive());
        QVERIFY(m_window->notebook()->textEditor());     // réparable à la main
        QCOMPARE(readFile(m_path), QByteArray("{ pas un dessin"));
        tabs()->currentEditor()->setText(QStringLiteral("{\"type\": \"excalidraw\", \"elements\": []}"));
        QTRY_VERIFY(drawing()->isActive());
    }

    void nouveauDessin()
    {
        m_window->notebook()->fileActions()->setNameAsker(
            [](const QString &, const QString &) { return QStringLiteral("Croquis"); });
        QVERIFY(run("notebook:new-drawing"));
        const QString path = m_dir + QStringLiteral("/Croquis.excalidraw");
        QVERIFY(QFile::exists(path));
        QVERIFY(drawing() && drawing()->isActive());
        QCOMPARE(count(), 0);
        rectangle();
        QVERIFY(m_window->notebook()->saveAll());
        QVERIFY(readFile(path).contains("rectangle"));
        // Renommé en note puis l'inverse.
        tabs()->currentEditor()->relocate(m_dir + QStringLiteral("/Croquis.md"));
        QVERIFY(!drawing());
        QVERIFY(m_window->notebook()->textEditor());
        tabs()->currentEditor()->relocate(path);
        QVERIFY(drawing() && drawing()->isActive());
        QCOMPARE(count(), 1);
    }

    void rechercheSansLesDessins()
    {
        writeFile(m_dir + QStringLiteral("/note.md"), "un rectangle\n");
        FileSearch::Request request;
        request.root = m_dir;
        request.options.pattern = QStringLiteral("e");
        request.skippedSuffixes = {DrawingTab::suffix()};
        QStringList found;
        const std::atomic<bool> cancel{false};
        FileSearch::run(request, cancel, [&](const FileHits &hits) { found << hits.displayName; });
        QVERIFY(found.contains(QStringLiteral("note.md")));
        QVERIFY(!found.contains(QStringLiteral("plan.excalidraw")));
    }
};

QTEST_MAIN(TestDrawingTab)
#include "tst_drawingtab.moc"
