// Listes de tâches dans le cahier : page posée sur l'onglet, enregistrement, commandes,
// protection du JSON caché dessous.

#include "app/CommandRegistry.h"
#include "app/FileActions.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "notebook/NotebookSpace.h"
#include "notebook/TodoDelegate.h"
#include "notebook/TodoEditor.h"
#include "notebook/TodoFilterBar.h"
#include "notebook/TodoList.h"
#include "notebook/TodoPage.h"
#include "notebook/TodoTab.h"

#include <QApplication>
#include <QDateEdit>
#include <QPushButton>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTest>

#include <memory>

class TestTodoTab : public QObject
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
    TodoTab *todo() { return TodoTab::of(tabs()->currentEditor()); }
    TodoPage *page() { return todo()->page(); }
    TodoList *list() { return page()->list(); }
    bool run(const char *id) { return m_window->commands()->run(QLatin1String(id)); }
    // Ouvre et laisse l'onglet lire son fichier (minuterie à 0 ms), comme avant tout geste réel.
    void open(const QString &path)
    {
        tabs()->openFile(path);
        QTest::qWait(10);
    }
    void type(const QString &text)
    {
        page()->field()->setFocus();
        QTest::keyClicks(page()->field(), text);
        QTest::keyClick(page()->field(), Qt::Key_Return);
    }

private Q_SLOTS:
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        const QString root = QFileInfo(m_tmp->path()).canonicalFilePath();
        m_dir = root + QStringLiteral("/cahier");
        QVERIFY(QDir().mkpath(m_dir));
        m_path = m_dir + QStringLiteral("/courses.todo");
        writeFile(m_path, R"({"type": "inkwell-todo", "version": 1, "tasks": [
            {"id": "p", "text": "pain", "done": false}, {"id": "l", "text": "lait", "done": false},
            {"id": "o", "text": "œufs", "done": true}]})");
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
        open(m_path);
        QVERIFY(todo() && todo()->isActive());
        QCOMPARE(page()->pendingView()->count(), 2);
        QCOMPARE(page()->doneView()->count(), 1);
        QVERIFY(page()->doneView()->isHidden());          // faites repliées
        QVERIFY(page()->doneToggle()->isVisible());
        QCOMPARE(page()->geometry(), tabs()->currentEditor()->rect());
        QCOMPARE(QApplication::focusWidget(), page()->field());
        QVERIFY(!m_window->notebook()->textEditor());
        // Posée sur l'éditeur, elle garde la police de l'interface et son propre fond.
        QCOMPARE(page()->font().family(), QApplication::font().family());
        QVERIFY(page()->font().family() != tabs()->currentEditor()->font().family());
        QCOMPARE(page()->backgroundRole(), QPalette::Window);
        QVERIFY(m_window->notebook()->saveAll());
        QTest::qWait(TodoTab::Delay * 2);
        QVERIFY(!tabs()->currentEditor()->isModified());
        QCOMPARE(readFile(m_path), before);
    }

    void resteDuTexteEnModeCode()
    {
        QVERIFY(run("notebook:toggle"));
        m_window->openFile(m_path);
        QVERIFY(!TodoTab::of(m_window->editorTabs()->currentEditor()));
    }

    void renommeEnDessin()
    {
        // La page de tâches laisse sa place ; le contenu n'est pas un dessin : montré comme texte.
        open(m_path);
        const QByteArray before = readFile(m_path);
        EditorTab *editor = tabs()->currentEditor();
        QSignalSpy messages(m_window->notebook(), &NotebookSpace::message);
        const QString drawing = m_path + QStringLiteral(".excalidraw");
        QString error;
        QVERIFY2(editor->saveAs(drawing, &error), qPrintable(error));
        QVERIFY(!TodoTab::of(editor));
        QVERIFY(PageTab::of(editor));
        QVERIFY(!PageTab::of(editor)->isActive());
        QVERIFY(!messages.isEmpty());
        QCOMPARE(editor->text().toUtf8(), before);
    }

    void ajouterEtEnregistrer()
    {
        open(m_path);
        type(QStringLiteral("beurre"));
        QCOMPARE(page()->field()->text(), QString());
        QCOMPARE(page()->pendingView()->count(), 3);
        QCOMPARE(page()->pendingView()->item(2)->text(), QStringLiteral("beurre"));
        QTRY_COMPARE_WITH_TIMEOUT(readFile(m_path), list()->toJson(), 4000);
        // Fermé aussitôt après un changement : rien de perdu.
        type(QStringLiteral("sel"));
        const QByteArray json = list()->toJson();
        QVERIFY(tabs()->closeCurrentTab());
        QCOMPARE(readFile(m_path), json);
        QVERIFY(json.contains("\"sel\""));
    }

    void cocherAuClavier()
    {
        open(m_path);
        QListWidget *view = page()->pendingView();
        QTest::keyClick(page()->field(), Qt::Key_Down);
        QCOMPARE(QApplication::focusWidget(), view);
        QCOMPARE(view->currentRow(), 0);
        QTest::keyClick(view, Qt::Key_Space);
        QTRY_COMPARE(list()->pendingCount(), 1);
        QCOMPARE(list()->text(2), QStringLiteral("pain"));
        QVERIFY(list()->isDone(2));
        QCOMPARE(page()->doneToggle()->text(), QStringLiteral("Faites (2)"));
        page()->doneToggle()->click();
        QVERIFY(page()->doneView()->isVisible());
    }

    void commandesVersLaListe()
    {
        open(m_path);
        QListWidget *view = page()->pendingView();
        view->setFocus();
        view->setCurrentRow(0);
        QVERIFY(run("editor:move-line-down"));
        QCOMPARE(list()->text(0), QStringLiteral("lait"));
        QCOMPARE(list()->text(1), QStringLiteral("pain"));
        QVERIFY(run("core:undo"));
        QCOMPARE(list()->text(0), QStringLiteral("pain"));
        QVERIFY(run("core:redo"));
        QCOMPARE(list()->text(0), QStringLiteral("lait"));
        view->setCurrentRow(0);
        QTest::keyClick(view, Qt::Key_Delete);
        QCOMPARE(list()->count(), 2);
        QCOMPARE(list()->text(0), QStringLiteral("pain"));
        // Commandes de texte : sans effet sur le JSON caché.
        QVERIFY(m_window->notebook()->saveAll());
        const QString text = tabs()->currentEditor()->text();
        for (const char *id : {"editor:join-lines", "editor:toggle-line-comments",
                               "line-ending-selector:convert-to-CRLF", "snippets:available"})
            run(id);
        QCOMPARE(tabs()->currentEditor()->text(), text);
        // Une touche sans rôle ne va pas s'écrire dans le texte dessous.
        for (QWidget *target : {static_cast<QWidget *>(page()->field()), static_cast<QWidget *>(view)})
            for (const Qt::Key key : {Qt::Key_Return, Qt::Key_Tab, Qt::Key_PageDown, Qt::Key_Z})
                QTest::keyClick(target, key);
        QCOMPARE(tabs()->currentEditor()->text(), text);
        // Dans le champ, ctrl-z annule la frappe, pas la liste.
        page()->field()->setFocus();
        QTest::keyClicks(page()->field(), QStringLiteral("xyz"));
        QVERIFY(run("core:undo"));
        QCOMPARE(page()->field()->text(), QString());
        QCOMPARE(list()->count(), 2);
    }

    void glisserReordonne()
    {
        open(m_path);
        // Ce que fait un glisser : la ligne change de place dans la vue.
        QListWidget *view = page()->pendingView();
        view->model()->moveRow({}, 1, {}, 0);
        QTRY_COMPARE(list()->text(0), QStringLiteral("lait"));
        QCOMPARE(list()->text(1), QStringLiteral("pain"));
    }

    void modifierUneTache()
    {
        open(m_path);
        QListWidgetItem *item = page()->pendingView()->item(0);
        item->setText(QStringLiteral("pain complet"));
        QTRY_COMPARE(list()->text(0), QStringLiteral("pain complet"));
        page()->pendingView()->item(0)->setText(QStringLiteral("  "));   // vide : refusé
        QTRY_COMPARE(page()->pendingView()->item(0)->text(), QStringLiteral("pain complet"));
    }

    void changeSurLeDisque()
    {
        open(m_path);
        writeFile(m_path, R"({"type": "inkwell-todo", "tasks": []})");
        QTRY_COMPARE_WITH_TIMEOUT(list()->count(), 0, 5000);
        QVERIFY(!tabs()->currentEditor()->isModified());
    }

    void illisible()
    {
        writeFile(m_path, "{ pas une liste");
        open(m_path);
        QVERIFY(todo() && !todo()->isActive());
        QVERIFY(m_window->notebook()->textEditor());     // réparable à la main
        QCOMPARE(readFile(m_path), QByteArray("{ pas une liste"));
        tabs()->currentEditor()->setText(QStringLiteral(R"({"type": "inkwell-todo", "tasks": []})"));
        QTRY_VERIFY(todo()->isActive());
    }

    void listeParDefaut()
    {
        // Créée à l'ouverture du cahier, vide et lisible ailleurs.
        const QString path = m_window->notebook()->todoPath();
        QCOMPARE(QFileInfo(path).absolutePath(), m_dir);
        QVERIFY(path.endsWith(QStringLiteral(".todo")));
        QVERIFY(readFile(path).contains("inkwell-todo"));
        QVERIFY(run("notebook:todo"));
        QTest::qWait(10);
        QCOMPARE(tabs()->currentEditor()->filePath(), path);
        QVERIFY(todo() && todo()->isActive());
        QCOMPARE(list()->count(), 0);
        type(QStringLiteral("ranger"));
        QVERIFY(m_window->notebook()->saveAll());
        QVERIFY(readFile(path).contains("\"ranger\""));
        // Jamais écrasée : la commande rouvre la même.
        QVERIFY(tabs()->closeCurrentTab());
        QVERIFY(run("notebook:todo"));
        QTest::qWait(10);
        QCOMPARE(list()->count(), 1);
        // Supprimée : refaite à la demande.
        QVERIFY(tabs()->closeCurrentTab());
        QVERIFY(QFile::remove(path));
        QVERIFY(run("notebook:todo"));
        QTest::qWait(10);
        QVERIFY(QFile::exists(path));
        QVERIFY(todo() && todo()->isActive());
        QCOMPARE(list()->count(), 0);
    }

    void renommeeEnNote()
    {
        open(m_path);
        tabs()->currentEditor()->relocate(m_dir + QStringLiteral("/courses.md"));
        QVERIFY(!todo());
        QVERIFY(m_window->notebook()->textEditor());
        tabs()->currentEditor()->relocate(m_path);
        QVERIFY(todo() && todo()->isActive());
        QCOMPARE(list()->count(), 3);
    }

    void dates()
    {
        const QDate today(2026, 12, 19);
        QCOMPARE(TodoDelegate::dateText(today), QStringLiteral("19/12/2026"));      // JJ/MM/AAAA, pas d'heure
        QCOMPARE(TodoDelegate::dateText(QDate(2026, 3, 2)), QStringLiteral("02/03/2026"));
        QVERIFY(TodoDelegate::dateText({}).isEmpty());
        // Tâche ajoutée : créée maintenant ; cochée : faite maintenant.
        open(m_path);
        type(QStringLiteral("beurre"));
        QListWidget *view = page()->pendingView();
        const QModelIndex last = view->model()->index(view->count() - 1, 0);
        QCOMPARE(TodoDelegate::label(last), TodoDelegate::dateText(QDate::currentDate()));   // sans « créée »
        QVERIFY(list()->created(list()->indexOf(last.data(TodoDelegate::IdRole).toString())).isValid());
        view->model()->setData(last, Qt::Checked, Qt::CheckStateRole);
        QTRY_COMPARE(list()->pendingCount(), 2);
        const QModelIndex done = page()->doneView()->model()->index(page()->doneView()->count() - 1, 0);
        const QString day = TodoDelegate::dateText(QDate::currentDate());
        QCOMPARE(TodoDelegate::label(done), day + QStringLiteral(" → ") + day);   // début et fin
        // Dates absentes du fichier : rien d'affiché.
        QVERIFY(TodoDelegate::label(view->model()->index(0, 0)).isEmpty());
    }

    void iconesDeLaLigne()
    {
        open(m_path);
        QListWidget *view = page()->pendingView();
        const auto click = [view](int row, TodoDelegate::Part part) {
            const QRect rect = view->visualRect(view->model()->index(row, 0));
            QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, TodoDelegate::partRect(rect, part).center());
        };
        click(0, TodoDelegate::Part::Circle);                     // coche « pain »
        QTRY_COMPARE(list()->pendingCount(), 1);
        QCOMPARE(list()->text(2), QStringLiteral("pain"));
        click(0, TodoDelegate::Part::Edit);                       // modifie « lait »
        QTRY_VERIFY(qobject_cast<QLineEdit *>(QApplication::focusWidget())
                    && QApplication::focusWidget() != page()->field());
        auto *editor = qobject_cast<QLineEdit *>(QApplication::focusWidget());
        QCOMPARE(editor->text(), QStringLiteral("lait"));
        editor->selectAll();
        QTest::keyClicks(editor, QStringLiteral("lait d'avoine"));
        QTest::keyClick(editor, Qt::Key_Return);
        QTRY_COMPARE(list()->text(0), QStringLiteral("lait d'avoine"));
        click(0, TodoDelegate::Part::Delete);                     // supprime-le
        QTRY_COMPARE(list()->count(), 2);
        QCOMPARE(list()->pendingCount(), 0);
        QVERIFY(!view->isVisible());                              // plus rien à faire
    }

    void rechercheSurLeTexte()
    {
        open(m_path);
        QListWidget *pending = page()->pendingView();
        QVERIFY(run("find-and-replace:show"));                    // ctrl-f
        QCOMPARE(QApplication::focusWidget(), page()->searchField());
        QTest::keyClicks(page()->searchField(), QStringLiteral("LAI"));
        QVERIFY(pending->item(0)->isHidden());                    // pain
        QVERIFY(!pending->item(1)->isHidden());                   // lait
        QCOMPARE(pending->height(), pending->sizeHintForRow(1));
        QVERIFY(page()->doneView()->isHidden());                  // œufs : pas trouvé
        // Une tâche faite trouvée est montrée, section repliée ou non.
        page()->searchField()->setText(QStringLiteral("œuf"));
        QVERIFY(!pending->isVisible());
        QVERIFY(page()->doneView()->isVisible());
        // Le fichier n'est pas touché par une recherche ; échap l'efface.
        QVERIFY(run("editor:consolidate-selections"));
        QCOMPARE(page()->searchField()->text(), QString());
        QVERIFY(!pending->item(0)->isHidden());
        QVERIFY(page()->doneView()->isHidden());
        QVERIFY(!tabs()->currentEditor()->isModified());
    }

    void tagAvantLeTexte()
    {
        open(m_path);
        QLineEdit *tag = page()->tagField();
        QCOMPARE(tag->maxLength(), TodoList::TagLength);
        tag->setFocus();
        QTest::keyClicks(tag, QStringLiteral("mai son123"));            // espace refusé, 6 au plus
        QCOMPARE(tag->text(), QStringLiteral("maison"));
        QTest::keyClick(tag, Qt::Key_Return);                           // sans texte : passe au texte
        QCOMPARE(QApplication::focusWidget(), page()->field());
        QCOMPARE(list()->count(), 3);
        type(QStringLiteral("balayer"));
        QCOMPARE(list()->count(), 4);
        QCOMPARE(list()->tag(2), QStringLiteral("maison"));
        QCOMPARE(tag->text(), QString());                              // vidé avec le texte
        QCOMPARE(page()->pendingView()->item(2)->data(TodoDelegate::TagRole).toString(), QStringLiteral("maison"));
        // Recherche sur le texte seul : le tag n'est pas cherché.
        page()->searchField()->setText(QStringLiteral("maison"));
        QVERIFY(page()->pendingView()->item(2)->isHidden());
        page()->searchField()->clear();
        // Clic sur la pastille : changer le tag.
        page()->setTagAsker([](const QString &current) {
            return current == QLatin1String("maison") ? QStringLiteral("menage") : QString();
        });
        QListWidget *view = page()->pendingView();
        QStyleOptionViewItem option;
        option.initFrom(view);
        option.rect = view->visualRect(view->model()->index(2, 0));
        option.font = view->font();
        const QRect pill = TodoDelegate::tagRect(option, QStringLiteral("maison"));
        QTest::mouseClick(view->viewport(), Qt::LeftButton, {}, pill.center());
        QTRY_COMPARE(list()->tag(2), QStringLiteral("menage"));
        QVERIFY(m_window->notebook()->saveAll());
        QVERIFY(readFile(m_path).contains("\"menage\""));
    }

    void tabEntreLesChamps()
    {
        open(m_path);
        const QString text = tabs()->currentEditor()->text();
        page()->tagField()->setFocus();
        QTest::keyClicks(page()->tagField(), QStringLiteral("auto"));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
        QCOMPARE(QApplication::focusWidget(), page()->field());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
        QCOMPARE(QApplication::focusWidget(), page()->pendingView());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);   // faites repliées : sautées
        QCOMPARE(QApplication::focusWidget(), page()->searchField());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
        QCOMPARE(QApplication::focusWidget(), page()->tagField());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Backtab);
        QCOMPARE(QApplication::focusWidget(), page()->searchField());
        QCOMPARE(page()->tagField()->text(), QStringLiteral("auto"));
        QCOMPARE(tabs()->currentEditor()->text(), text);              // rien d'écrit dessous
    }

    void modifierTexteEtTag()
    {
        open(m_path);
        QListWidget *view = page()->pendingView();
        const QString text = tabs()->currentEditor()->text();
        const auto startEditing = [&](int row) -> TodoEditor * {
            view->setFocus();
            view->setCurrentRow(row);
            QTest::keyClick(view, Qt::Key_F2);
            auto *editor = view->findChild<TodoEditor *>();
            return editor && editor->isVisible() ? editor : nullptr;
        };
        TodoEditor *editor = startEditing(0);
        QVERIFY(editor);
        QCOMPARE(QApplication::focusWidget(), editor->textField());
        QCOMPARE(editor->textField()->text(), QStringLiteral("pain"));
        QCOMPARE(editor->tagField()->text(), QString());
        QTest::keyClicks(editor->textField(), QStringLiteral("pain complet"));
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);          // au tag, éditeur ouvert
        QCOMPARE(QApplication::focusWidget(), editor->tagField());
        QTest::keyClicks(editor->tagField(), QStringLiteral("course123"));   // 6 au plus
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Backtab);
        QCOMPARE(QApplication::focusWidget(), editor->textField());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Return);
        QTRY_COMPARE(list()->tag(0), QStringLiteral("course"));
        QCOMPARE(list()->text(0), QStringLiteral("pain complet"));
        QVERIFY(run("core:undo"));                                         // une seule annulation
        QCOMPARE(list()->text(0), QStringLiteral("pain"));
        QCOMPARE(list()->tag(0), QString());
        // Échap annule.
        editor = startEditing(1);
        QVERIFY(editor);
        QTest::keyClicks(editor->textField(), QStringLiteral("rien"));
        QVERIFY(run("editor:consolidate-selections"));
        QTRY_VERIFY(!view->findChild<TodoEditor *>() || !view->findChild<TodoEditor *>()->isVisible());
        QTest::qWait(10);
        QCOMPARE(list()->text(1), QStringLiteral("lait"));
        // Cliquer ailleurs garde la saisie ; tag vidé : retiré.
        list()->setTag(1, QStringLiteral("frais"));
        editor = startEditing(1);
        QVERIFY(editor);
        QCOMPARE(editor->tagField()->text(), QStringLiteral("frais"));
        editor->tagField()->clear();
        page()->field()->setFocus();
        QTRY_COMPARE(list()->tag(1), QString());
        QCOMPARE(list()->text(1), QStringLiteral("lait"));
        QVERIFY(m_window->notebook()->saveAll());
        QVERIFY(tabs()->currentEditor()->text() != text);   // écrit dans le fichier, pas de touche perdue dedans
        QVERIFY(!tabs()->currentEditor()->text().contains(QLatin1Char('\t')));
    }

    void filtresTagEtDates()
    {
        writeFile(m_path, R"({"type": "inkwell-todo", "version": 1, "tasks": [
            {"id": "a", "text": "garage", "tag": "auto", "created": "2026-12-10"},
            {"id": "b", "text": "pain", "tag": "maison", "created": "2026-11-01"},
            {"id": "c", "text": "Paul", "created": "2026-12-02"},
            {"id": "d", "text": "voiture", "tag": "auto", "done": true, "created": "2026-10-01", "doneAt": "2026-10-05"}]})");
        open(m_path);
        const QByteArray before = readFile(m_path);
        TodoFilterBar *bar = page()->filterBar();
        QListWidget *pending = page()->pendingView();
        const auto visible = [](const QListWidget *view) {
            QStringList out;
            for (int row = 0; row < view->count(); ++row)
                if (!view->item(row)->isHidden())
                    out << view->item(row)->text();
            return out;
        };
        QCOMPARE(bar->chips().size(), 3);                                   // auto, maison, sans tag
        QCOMPARE(bar->chips().at(0)->text(), QStringLiteral("auto"));
        QVERIFY(!bar->clearButton()->isVisible());
        // Un seul tag à la fois ; deuxième clic : éteint.
        bar->chips().at(0)->click();
        QCOMPARE(visible(pending), QStringList{QStringLiteral("garage")});
        QVERIFY(page()->doneView()->isVisible());                           // faite trouvée, montrée
        QCOMPARE(visible(page()->doneView()), QStringList{QStringLiteral("voiture")});
        QVERIFY(bar->clearButton()->isVisible());
        bar->chips().at(2)->click();                                        // sans tag
        QVERIFY(!bar->chips().at(0)->isChecked());
        QCOMPARE(visible(pending), QStringList{QStringLiteral("Paul")});
        bar->chips().at(2)->click();
        QVERIFY(!bar->byTag());
        QCOMPARE(visible(pending).size(), 3);
        // Période par les champs du panneau : en cours pendant.
        const QList<QDateEdit *> edits = bar->findChildren<QDateEdit *>();
        QCOMPARE(edits.size(), 2);
        edits.at(0)->setDate(QDate(2026, 12, 1));
        QCOMPARE(bar->from(), QDate(2026, 12, 1));
        QVERIFY(!bar->to().isValid());
        QCOMPARE(bar->periodButton()->text(), QStringLiteral("depuis le 01/12/2026"));
        QCOMPARE(visible(pending).size(), 3);                               // pas finies : en cours encore
        QVERIFY(visible(page()->doneView()).isEmpty());                    // finie en octobre
        edits.at(1)->setDate(QDate(2026, 12, 5));
        QCOMPARE(bar->periodButton()->text(), QStringLiteral("01/12/2026 → 05/12/2026"));
        QCOMPARE(visible(pending), (QStringList{QStringLiteral("pain"), QStringLiteral("Paul")}));
        // Bornes à l'envers : remises dans l'ordre.
        bar->setPeriod(QDate(2026, 12, 5), QDate(2026, 12, 1));
        QCOMPARE(bar->from(), QDate(2026, 12, 1));
        // Tout se cumule avec la recherche ; « Effacer les filtres » remet tout.
        bar->chips().at(1)->click();                                        // maison
        page()->searchField()->setText(QStringLiteral("PAIN"));
        QCOMPARE(visible(pending), QStringList{QStringLiteral("pain")});
        bar->clearButton()->click();
        QVERIFY(!bar->isActive());
        QCOMPARE(page()->searchField()->text(), QString());
        QCOMPARE(bar->periodButton()->text(), QStringLiteral("Dates : toutes"));
        QCOMPARE(edits.at(0)->date(), QDate(2000, 1, 1));                   // champ vidé (« — »)
        QCOMPARE(visible(pending).size(), 3);
        QVERIFY(!bar->clearButton()->isVisible());
        QCOMPARE(readFile(m_path), before);                                 // filtrer n'écrit rien
        // Tag allumé qui disparaît : filtre retiré.
        bar->chips().at(1)->click();
        QCOMPARE(visible(pending), QStringList{QStringLiteral("pain")});
        list()->setTag(list()->indexOf(QStringLiteral("b")), QString());
        QVERIFY(!bar->byTag());
        QCOMPARE(bar->chips().size(), 2);                                   // auto, sans tag
        QCOMPARE(visible(pending).size(), 3);
    }

    void raccourcisDePeriode()
    {
        using P = TodoFilterBar::Preset;
        const QDate saturday(2026, 12, 19);
        QCOMPARE(TodoFilterBar::preset(P::Week, saturday), std::pair(QDate(2026, 12, 14), QDate(2026, 12, 20)));
        QCOMPARE(TodoFilterBar::preset(P::Week, QDate(2026, 12, 14)).first, QDate(2026, 12, 14));   // lundi
        QCOMPARE(TodoFilterBar::preset(P::Week, QDate(2026, 12, 20)).first, QDate(2026, 12, 14));   // dimanche
        QCOMPARE(TodoFilterBar::preset(P::Week, QDate(2026, 12, 31)), std::pair(QDate(2026, 12, 28), QDate(2027, 1, 3)));
        QCOMPARE(TodoFilterBar::preset(P::Month, QDate(2028, 2, 10)), std::pair(QDate(2028, 2, 1), QDate(2028, 2, 29)));
        QCOMPARE(TodoFilterBar::preset(P::Year, saturday), std::pair(QDate(2026, 1, 1), QDate(2026, 12, 31)));
        // Boutons du panneau : plus d'« Aujourd'hui ».
        open(m_path);
        QStringList buttons;
        for (const QPushButton *button : page()->filterBar()->findChildren<QPushButton *>())
            buttons << button->text();
        QCOMPARE(buttons, (QStringList{QStringLiteral("Cette semaine"), QStringLiteral("Ce mois"),
                                       QStringLiteral("Cette année"), QStringLiteral("Toutes")}));
    }
};

QTEST_MAIN(TestTodoTab)
#include "tst_todotab.moc"
