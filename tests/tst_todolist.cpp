// Liste de tâches (.todo) sans widgets : JSON, changements, annulation.

#include "notebook/TodoList.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>

class TestTodoList : public QObject
{
    Q_OBJECT

    static QStringList texts(const TodoList &list)
    {
        QStringList out;
        for (int i = 0; i < list.count(); ++i)
            out << list.text(i);
        return out;
    }

private Q_SLOTS:
    void vide()
    {
        TodoList list;
        QVERIFY(list.fromJson(""));
        QCOMPARE(list.count(), 0);
        const QJsonObject root = QJsonDocument::fromJson(list.toJson()).object();
        QCOMPARE(root.value(QStringLiteral("type")).toString(), QStringLiteral("inkwell-todo"));
        QVERIFY(root.value(QStringLiteral("tasks")).isArray());
    }

    void illisible_data()
    {
        QTest::addColumn<QByteArray>("json");
        QTest::newRow("pas du JSON") << QByteArray("{ pas une liste");
        QTest::newRow("tableau") << QByteArray("[]");
        QTest::newRow("autre type") << QByteArray(R"({"type": "excalidraw"})");
        QTest::newRow("tasks objet") << QByteArray(R"({"type": "inkwell-todo", "tasks": {}})");
        QTest::newRow("tâche nombre") << QByteArray(R"({"type": "inkwell-todo", "tasks": [3]})");
    }
    void illisible()
    {
        QFETCH(QByteArray, json);
        TodoList list;
        list.add(QStringLiteral("garder"));
        QString error;
        QVERIFY(!list.fromJson(json, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(texts(list), QStringList{QStringLiteral("garder")});   // inchangée
    }

    void champsInconnusGardes()
    {
        const QByteArray json = R"({"type": "inkwell-todo", "version": 1, "couleur": "bleu",
            "tasks": [{"id": "a", "text": "un", "done": false, "etiquette": "maison"},
                      {"id": "b", "text": "deux", "done": true}]})";
        TodoList list;
        QVERIFY(list.fromJson(json));
        list.add(QStringLiteral("trois"));
        const QJsonObject root = QJsonDocument::fromJson(list.toJson()).object();
        QCOMPARE(root.value(QStringLiteral("couleur")).toString(), QStringLiteral("bleu"));
        const QJsonArray tasks = root.value(QStringLiteral("tasks")).toArray();
        QCOMPARE(tasks.size(), 3);
        QCOMPARE(tasks.at(0).toObject().value(QStringLiteral("etiquette")).toString(), QStringLiteral("maison"));
        QCOMPARE(texts(list), (QStringList{QStringLiteral("un"), QStringLiteral("trois"), QStringLiteral("deux")}));
        // Aller-retour exact.
        TodoList again;
        QVERIFY(again.fromJson(list.toJson()));
        QCOMPARE(again.toJson(), list.toJson());
    }

    void faitesEnBas()
    {
        const QByteArray json = R"({"type": "inkwell-todo", "tasks": [
            {"id": "a", "text": "fait", "done": true}, {"text": "à faire"}, {"id": "a", "text": "double"}]})";
        TodoList list;
        QVERIFY(list.fromJson(json));
        QCOMPARE(texts(list), (QStringList{QStringLiteral("à faire"), QStringLiteral("double"), QStringLiteral("fait")}));
        QCOMPARE(list.pendingCount(), 2);
        // Identifiants manquants ou en double : refaits, tous différents.
        QStringList ids;
        for (int i = 0; i < list.count(); ++i)
            ids << list.id(i);
        ids.removeDuplicates();
        QCOMPARE(ids.size(), 3);
        QVERIFY(!ids.contains(QString()));
    }

    void ajouter()
    {
        TodoList list;
        QSignalSpy changed(&list, &TodoList::changed);
        QVERIFY(list.add(QStringLiteral("  ")).isEmpty());
        QCOMPARE(changed.count(), 0);
        const QString id = list.add(QStringLiteral("  Appeler\n le garage "));
        QVERIFY(!id.isEmpty());
        QCOMPARE(list.text(list.indexOf(id)), QStringLiteral("Appeler le garage"));
        QCOMPARE(changed.count(), 1);
        const QStringList ids = list.addLines(QStringLiteral("- [ ] pain\n\n* lait\n- [x] œufs\n"));
        QCOMPARE(ids.size(), 3);
        QCOMPARE(texts(list), (QStringList{QStringLiteral("Appeler le garage"), QStringLiteral("pain"),
                                           QStringLiteral("lait"), QStringLiteral("œufs")}));
    }

    void cocher()
    {
        TodoList list;
        list.addLines(QStringLiteral("a\nb\nc"));
        list.setDone(0, true);
        QCOMPARE(texts(list), (QStringList{QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("a")}));
        QVERIFY(list.isDone(2));
        QCOMPARE(list.pendingCount(), 2);
        QJsonObject task = QJsonDocument::fromJson(list.toJson()).object()
                               .value(QStringLiteral("tasks")).toArray().at(2).toObject();
        QCOMPARE(task.value(QStringLiteral("doneAt")).toString(), QDate::currentDate().toString(Qt::ISODate));   // jour seul
        QCOMPARE(list.doneAt(2), QDate::currentDate());
        list.setDone(2, false);   // revient en fin des tâches à faire
        QCOMPARE(texts(list), (QStringList{QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("a")}));
        QVERIFY(!list.isDone(2));
        task = QJsonDocument::fromJson(list.toJson()).object().value(QStringLiteral("tasks")).toArray().at(2).toObject();
        QVERIFY(task.value(QStringLiteral("doneAt")).isNull());
    }

    void deplacerSupprimer()
    {
        TodoList list;
        list.addLines(QStringLiteral("a\nb\nc\nd"));
        list.setDone(3, true);
        list.move(0, 2);
        QCOMPARE(texts(list), (QStringList{QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("a"), QStringLiteral("d")}));
        list.move(2, 3);   // pas entre à faire et faites
        QCOMPARE(list.text(3), QStringLiteral("d"));
        list.reorderPending({list.id(2), list.id(0)});
        QCOMPARE(texts(list), (QStringList{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")}));
        list.remove({list.id(1), list.id(3)});
        QCOMPARE(texts(list), (QStringList{QStringLiteral("a"), QStringLiteral("c")}));
        list.setDone(0, true);
        list.removeDone();
        QCOMPARE(texts(list), QStringList{QStringLiteral("c")});
        list.setText(0, QStringLiteral(" "));   // vide : refusé
        QCOMPARE(list.text(0), QStringLiteral("c"));
        list.setText(0, QStringLiteral("cc"));
        QCOMPARE(list.text(0), QStringLiteral("cc"));
    }

    void annuler()
    {
        TodoList list;
        QVERIFY(!list.canUndo());
        list.add(QStringLiteral("a"));
        list.add(QStringLiteral("b"));
        list.setDone(0, true);
        const QByteArray done = list.toJson();
        list.undo();
        QCOMPARE(texts(list), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
        QVERIFY(!list.isDone(0));
        list.undo();
        list.undo();
        QCOMPARE(list.count(), 0);
        QVERIFY(!list.canUndo());
        list.redo();
        list.redo();
        list.redo();
        QCOMPARE(list.toJson(), done);
        QVERIFY(!list.canRedo());
        list.undo();
        list.add(QStringLiteral("c"));   // nouvelle branche : plus de rétablir
        QVERIFY(!list.canRedo());
        QVERIFY(list.fromJson(list.toJson()));   // relu : historique effacé
        QVERIFY(!list.canUndo());
    }

    void recherche()
    {
        QVERIFY(TodoList::matches(QStringLiteral("Appeler le garage"), QString()));
        QVERIFY(TodoList::matches(QStringLiteral("Appeler le garage"), QStringLiteral("GARAGE")));
        QVERIFY(TodoList::matches(QStringLiteral("Réviser l'élève"), QStringLiteral("eleve revis")));
        QVERIFY(TodoList::matches(QStringLiteral("Appeler le garage"), QStringLiteral("  garage   appel ")));
        QVERIFY(!TodoList::matches(QStringLiteral("Appeler le garage"), QStringLiteral("garage pain")));
    }

    void tags()
    {
        QCOMPARE(TodoList::cleanTag(QStringLiteral(" mai son long ")), QStringLiteral("maison"));
        QCOMPARE(TodoList::cleanTag(QStringLiteral("abcdefgh")), QStringLiteral("abcdef"));
        TodoList list;
        list.add(QStringLiteral("sans"));
        list.add(QStringLiteral("avec"), QStringLiteral("auto"));
        QCOMPARE(list.tag(0), QString());
        QCOMPARE(list.tag(1), QStringLiteral("auto"));
        QJsonArray tasks = QJsonDocument::fromJson(list.toJson()).object().value(QStringLiteral("tasks")).toArray();
        QVERIFY(!tasks.at(0).toObject().contains(QStringLiteral("tag")));   // absent plutôt que vide
        QCOMPARE(tasks.at(1).toObject().value(QStringLiteral("tag")).toString(), QStringLiteral("auto"));
        list.setTag(0, QStringLiteral("perso"));
        QCOMPARE(list.tag(0), QStringLiteral("perso"));
        list.setTag(1, QString());
        tasks = QJsonDocument::fromJson(list.toJson()).object().value(QStringLiteral("tasks")).toArray();
        QVERIFY(!tasks.at(1).toObject().contains(QStringLiteral("tag")));
        list.undo();
        QCOMPARE(list.tag(1), QStringLiteral("auto"));
        // Tag trop long écrit à la main : coupé à la lecture.
        QVERIFY(list.fromJson(R"({"type": "inkwell-todo", "tasks": [{"id": "a", "text": "x", "tag": "beaucouptroplong"}]})"));
        QCOMPARE(list.tag(0), QStringLiteral("beauco"));
    }

    void anciennesDatesAvecHeure()
    {
        TodoList list;
        QVERIFY(list.fromJson(R"({"type": "inkwell-todo", "tasks": [
            {"id": "a", "text": "x", "done": true, "created": "2026-12-02T10:00:00", "doneAt": "2026-12-19T08:30:00"}]})"));
        QCOMPARE(list.created(0), QDate(2026, 12, 2));
        QCOMPARE(list.doneAt(0), QDate(2026, 12, 19));
        list.add(QStringLiteral("neuve"));
        const QJsonObject task = QJsonDocument::fromJson(list.toJson()).object()
                                     .value(QStringLiteral("tasks")).toArray().at(0).toObject();
        QCOMPARE(task.value(QStringLiteral("created")).toString(), QDate::currentDate().toString(Qt::ISODate));
    }
};

QTEST_MAIN(TestTodoList)
#include "tst_todolist.moc"
