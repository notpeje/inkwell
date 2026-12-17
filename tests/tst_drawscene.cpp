// Scène : fichier .excalidraw sans perte, textes dans les formes, annulation, copies.

#include "draw/DrawScene.h"
#include "draw/HandFont.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using Type = DrawElement::Type;

namespace {

// Extrait au format d'Excalidraw, avec des champs et des types qu'Inkwell ne gère pas.
const QByteArray Sample = [] {
    QFile file(QStringLiteral(IK_TEST_DATA "/echantillon.excalidraw"));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}();

DrawElement box(double x, double y, double w, double h)
{
    DrawElement e = DrawElement::create(Type::Rectangle);
    e.rect = QRectF(x, y, w, h);
    return e;
}

} // namespace

class TestDrawScene : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void handFontIsEmbedded()
    {
        QVERIFY(HandFont::font(20).family().contains(QStringLiteral("Virgil")));
    }

    void roundTripKeepsEverything()
    {
        DrawScene scene;
        QString error;
        QVERIFY(scene.fromJson(Sample, &error));
        QVERIFY(!scene.isModified());
        QCOMPARE(QJsonDocument::fromJson(scene.toJson()), QJsonDocument::fromJson(Sample));
    }

    void movingChangesOnlyPosition()
    {
        DrawScene scene;
        QString error;
        QVERIFY(scene.fromJson(Sample, &error));
        DrawElement e = *scene.find(QStringLiteral("r"));
        e.rect.translate(5, 0);
        scene.update(e);
        QJsonObject expected = QJsonDocument::fromJson(Sample)["elements"][0].toObject();
        expected["x"] = 15;
        QCOMPARE(QJsonDocument::fromJson(scene.toJson())["elements"][0].toObject(), expected);
    }

    void rejectsOtherFiles()
    {
        DrawScene scene;
        scene.append(box(0, 0, 10, 10));
        QString error;
        QVERIFY(!scene.fromJson("pas du json", &error));
        QVERIFY(!scene.fromJson("{\"a\": 1}", &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(scene.elements().size(), 1);   // dessin courant intact
    }

    void saveAndLoad()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("a.excalidraw"));
        DrawScene scene;
        scene.append(box(1, 2, 30, 40));
        scene.setBoundText(scene.elements()[0].id, QStringLiteral("Été"), {});
        QVERIFY(scene.isModified());
        QString error;
        QVERIFY(scene.save(path, &error));
        QVERIFY(!scene.isModified());
        DrawScene other;
        QVERIFY(other.load(path, &error));
        QCOMPARE(other.elements().size(), 2);
        QCOMPARE(other.elements()[1].text, QStringLiteral("Été"));
        QCOMPARE(other.elements()[1].containerId, other.elements()[0].id);
        QVERIFY(!scene.save(dir.filePath(QStringLiteral("absent/a.excalidraw")), &error));
    }

    void boundText()
    {
        DrawScene scene;
        scene.append(box(100, 100, 40, 30));
        const QString id = scene.elements()[0].id;
        scene.setBoundText(id, QStringLiteral("Une longue étiquette"), {});
        const DrawElement *label = scene.boundText(id);
        QVERIFY(label);
        // La forme s'agrandit autour de son centre, le texte y est centré.
        QVERIFY(scene.find(id)->rect.contains(label->rect));
        QCOMPARE(scene.find(id)->rect.center(), QPointF(120, 115));
        QCOMPARE(label->rect.center(), QPointF(120, 115));
        // Texte vidé : il disparaît, et la forme ne le cite plus.
        scene.setBoundText(id, QStringLiteral("  "), {});
        QVERIFY(!scene.boundText(id));
        QVERIFY(scene.elements()[0].raw["boundElements"].toArray().isEmpty());
    }

    void removeCleansLinks()
    {
        DrawScene scene;
        QString error;
        QVERIFY(scene.fromJson(Sample, &error));
        scene.remove({QStringLiteral("r")});
        QVERIFY(scene.find(QStringLiteral("a"))->raw["endBinding"].isNull());
    }

    void undoRedo()
    {
        DrawScene scene;
        auto before = scene.elements();
        scene.append(box(0, 0, 10, 10));
        scene.commit(before);
        scene.commit(scene.elements());   // rien n'a changé : pas d'étape
        QVERIFY(scene.canUndo());
        scene.undo();
        QVERIFY(scene.elements().isEmpty());
        QVERIFY(!scene.canUndo());
        QVERIFY(!scene.isModified());
        scene.redo();
        QCOMPARE(scene.elements().size(), 1);
    }

    void copiesAreIndependent()
    {
        DrawScene scene;
        scene.append(box(0, 0, 100, 60));
        const QString id = scene.elements()[0].id;
        scene.setBoundText(id, QStringLiteral("a"), {});
        QCOMPARE(scene.insertCopies(scene.elements(), {20, 20}).size(), 2);
        QCOMPARE(scene.elements().size(), 4);
        const DrawElement &copy = scene.elements()[2], &label = scene.elements()[3];
        QVERIFY(copy.id != id);
        QCOMPARE(label.containerId, copy.id);
        QCOMPARE(copy.raw["boundElements"][0]["id"].toString(), label.id);
        QCOMPARE(copy.rect.topLeft(), scene.elements()[0].rect.topLeft() + QPointF(20, 20));
    }

    void flatLineBounds()
    {
        DrawScene scene;
        DrawElement line = DrawElement::create(Type::Line);
        line.setScenePoints({{50, 10}, {0, 10}});
        scene.append(line);
        scene.append(box(100, 100, 10, 10));
        QCOMPARE(scene.bounds(), QRectF(QPointF(0, 10), QPointF(110, 110)));
        line.mapRect(line.bounds(), QRectF(0, 10, 100, 0));
        QCOMPARE(line.scenePoints(), (QList<QPointF>{{100, 10}, {0, 10}}));
    }
};

QTEST_MAIN(TestDrawScene)
#include "tst_drawscene.moc"
