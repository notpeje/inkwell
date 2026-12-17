// Gestes de la souris et du clavier sur la feuille.

#include "draw/DrawCanvas.h"
#include "draw/TextOverlay.h"

#include <QSignalSpy>
#include <QTest>
#include <QWheelEvent>

#include <memory>

using Tool = DrawCanvas::Tool;
using Type = DrawElement::Type;

class TestDrawCanvas : public QObject
{
    Q_OBJECT

    std::unique_ptr<DrawCanvas> m_canvas;

    void drag(QPoint from, QPoint to, Qt::KeyboardModifiers modifiers = {})
    {
        QTest::mousePress(m_canvas.get(), Qt::LeftButton, modifiers, from);
        for (int i = 1; i <= 5; ++i)
            move(from + (to - from) * i / 5, Qt::LeftButton, modifiers);
        QTest::mouseRelease(m_canvas.get(), Qt::LeftButton, modifiers, to);
    }
    void move(QPoint to, Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers)
    {
        QMouseEvent event(QEvent::MouseMove, to, m_canvas->mapToGlobal(to), Qt::NoButton, buttons, modifiers);
        QCoreApplication::sendEvent(m_canvas.get(), &event);
    }
    const DrawElement &at(int i) { return m_canvas->scene().elements()[i]; }
    qsizetype count() { return m_canvas->scene().elements().size(); }
    void draw(Tool tool, QPoint from, QPoint to, Qt::KeyboardModifiers modifiers = {})
    {
        m_canvas->setTool(tool);
        drag(from, to, modifiers);
    }
    void type(const QString &text)
    {
        auto *overlay = m_canvas->findChild<TextOverlay *>();
        overlay->insertPlainText(text);
        QTest::keyClick(overlay, Qt::Key_Escape);
    }

private Q_SLOTS:
    void init()
    {
        m_canvas = std::make_unique<DrawCanvas>();
        m_canvas->resize(800, 600);
        m_canvas->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_canvas.get()));
    }

    void createShapes()
    {
        draw(Tool::Rectangle, {200, 200}, {100, 120});   // vers le haut à gauche
        QCOMPARE(count(), 1);
        QCOMPARE(at(0).rect, QRectF(100, 120, 100, 80));
        QCOMPARE(m_canvas->tool(), Tool::Select);
        QCOMPARE(m_canvas->selection(), QSet<QString>{at(0).id});

        draw(Tool::Ellipse, {300, 300}, {400, 340}, Qt::ShiftModifier);
        QCOMPARE(at(1).rect.size(), QSizeF(100, 100));   // cercle

        draw(Tool::Arrow, {10, 10}, {110, 13}, Qt::ShiftModifier);
        QCOMPARE(at(2).type, Type::Arrow);
        QVERIFY(qAbs(at(2).points.last().y()) < 1e-6);   // bien droite
    }

    void clickCreatesNothing()
    {
        m_canvas->setTool(Tool::Rectangle);
        QTest::mouseClick(m_canvas.get(), Qt::LeftButton, {}, {50, 50});
        QCOMPARE(count(), 0);
        QVERIFY(!m_canvas->scene().canUndo());
    }

    void pencilStaysInHand()
    {
        draw(Tool::Pencil, {50, 50}, {250, 60});
        QCOMPARE(at(0).type, Type::Freedraw);
        QCOMPARE(m_canvas->tool(), Tool::Pencil);
    }

    void moveWithText()
    {
        draw(Tool::Rectangle, {100, 100}, {300, 200});
        QTest::mouseDClick(m_canvas.get(), Qt::LeftButton, {}, {200, 150});
        QVERIFY(m_canvas->isEditingText());
        type(QStringLiteral("Bonjour"));
        QVERIFY(!m_canvas->isEditingText());
        QCOMPARE(count(), 2);
        QCOMPARE(at(1).rect.center(), QPointF(200, 150));
        drag({100, 150}, {150, 170});   // par le bord
        QCOMPARE(at(0).rect.topLeft(), QPointF(150, 120));
        QCOMPARE(at(1).rect.center(), QPointF(250, 170));
        m_canvas->undo();
        QCOMPARE(at(0).rect.topLeft(), QPointF(100, 100));
        m_canvas->deleteSelection();
        QCOMPARE(count(), 0);           // le texte part avec sa forme
    }

    void resizeKeepsOppositeCorner()
    {
        draw(Tool::Rectangle, {100, 100}, {200, 200});
        drag({204, 204}, {254, 304});
        QCOMPARE(at(0).rect, QRectF(100, 100, 150, 200));
        drag({96, 96}, {346, 96});      // traverse le bord opposé : la forme se retourne
        QCOMPARE(at(0).rect, QRectF(250, 100, 100, 200));
    }

    void lineEndsMove()
    {
        draw(Tool::Line, {100, 100}, {200, 100});
        drag({200, 100}, {220, 180});
        QCOMPARE(at(0).scenePoints(), (QList<QPointF>{{100, 100}, {220, 180}}));
        drag({100, 100}, {90, 80});
        QCOMPARE(at(0).scenePoints(), (QList<QPointF>{{90, 80}, {220, 180}}));
    }

    void rubberBandAndShift()
    {
        draw(Tool::Rectangle, {100, 100}, {150, 150});
        draw(Tool::Rectangle, {200, 100}, {250, 150});
        drag({80, 80}, {270, 170});
        QCOMPARE(m_canvas->selection().size(), 2);
        QTest::mouseClick(m_canvas.get(), Qt::LeftButton, Qt::ShiftModifier, {100, 125});
        QCOMPARE(m_canvas->selection(), QSet<QString>{at(1).id});
        QTest::mouseClick(m_canvas.get(), Qt::LeftButton, {}, {500, 500});
        QVERIFY(m_canvas->selection().isEmpty());
    }

    void freeText()
    {
        m_canvas->setTool(Tool::Text);
        QTest::mouseClick(m_canvas.get(), Qt::LeftButton, {}, {300, 300});
        type(QStringLiteral("À faire\nça"));
        QCOMPARE(count(), 1);
        QCOMPARE(at(0).text, QStringLiteral("À faire\nça"));
        QCOMPARE(at(0).rect.height(), 2 * 20 * 1.25);
        QCOMPARE(m_canvas->tool(), Tool::Select);
        // Texte vide : rien n'est créé.
        m_canvas->setTool(Tool::Text);
        QTest::mouseClick(m_canvas.get(), Qt::LeftButton, {}, {500, 500});
        type({});
        QCOMPARE(count(), 1);
    }

    void escapeCancelsGesture()
    {
        m_canvas->setTool(Tool::Rectangle);
        QTest::mousePress(m_canvas.get(), Qt::LeftButton, {}, {100, 100});
        move({200, 200}, Qt::LeftButton, {});
        QTest::keyClick(m_canvas.get(), Qt::Key_Escape);
        QTest::mouseRelease(m_canvas.get(), Qt::LeftButton, {}, {200, 200});
        QCOMPARE(count(), 0);
    }

    void zoomKeepsPointUnderMouse()
    {
        const QPointF mouse(200, 150);
        const QPointF before = m_canvas->toScene(mouse);
        QWheelEvent wheel(mouse, m_canvas->mapToGlobal(mouse), {}, {0, 240}, Qt::NoButton, {}, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(m_canvas.get(), &wheel);
        QVERIFY(m_canvas->zoom() > 1.2);
        QVERIFY(QLineF(m_canvas->toScene(mouse), before).length() < 1e-6);
    }

    void styleAppliesToSelection()
    {
        draw(Tool::Rectangle, {100, 100}, {200, 200});
        m_canvas->setStroke(Qt::red);
        m_canvas->setFill(Qt::yellow);
        QCOMPARE(at(0).stroke, QColor(Qt::red));
        QCOMPARE(at(0).fill, QColor(Qt::yellow));
        m_canvas->undo();
        QVERIFY(!at(0).fill.isValid());
    }

    void copyPaste()
    {
        draw(Tool::Rectangle, {100, 100}, {200, 200});
        m_canvas->copySelection();
        m_canvas->paste();
        QCOMPARE(count(), 2);
        QCOMPARE(at(1).rect.topLeft(), QPointF(120, 120));
        m_canvas->duplicateSelection();
        QCOMPARE(count(), 3);
    }
};

QTEST_MAIN(TestDrawCanvas)
#include "tst_drawcanvas.moc"
