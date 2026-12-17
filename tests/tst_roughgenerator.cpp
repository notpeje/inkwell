// Tracé fait main : suite aléatoire, reproductibilité, fidélité à la forme demandée.

#include "draw/RoughGenerator.h"
#include "draw/StrokeSmoother.h"

#include <QTest>

class TestRoughGenerator : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void randomSequence()
    {
        // Math.imul(48271, graine) & 0x7fffffff, comme rough.js.
        RoughOptions options;
        options.seed = 1;
        RoughGenerator rough(options);
        QCOMPARE(rough.random() * 2147483648.0, 48271.0);
        QCOMPARE(rough.random() * 2147483648.0, double((48271ull * 48271ull) & 0x7fffffff));
        for (int i = 0; i < 1000; ++i) {
            const double r = rough.random();
            QVERIFY(r >= 0 && r < 1);
        }
    }

    void sameSeedSamePath()
    {
        RoughOptions options;
        options.seed = 4242;
        const QRectF box(0, 0, 200, 100);
        QCOMPARE(RoughGenerator(options).rectangle(box), RoughGenerator(options).rectangle(box));
        RoughOptions other = options;
        other.seed = 4243;
        QVERIFY(RoughGenerator(options).rectangle(box) != RoughGenerator(other).rectangle(box));
    }

    void staysNearShape()
    {
        for (int seed = 1; seed < 200; ++seed) {
            RoughOptions options;
            options.seed = seed;
            const QRectF box(0, 0, 220, 130);
            const QRectF limit = box.adjusted(-8, -8, 8, 8);
            const QRectF inner = box.adjusted(8, 8, -8, -8);
            options.curveFitting = 1;
            for (const QPainterPath &path : {RoughGenerator(options).rectangle(box),
                                             RoughGenerator(options).roundedRectangle(box, 32),
                                             RoughGenerator(options).ellipse(box)}) {
                QVERIFY(limit.contains(path.boundingRect()));
                QVERIFY(path.boundingRect().contains(inner));
            }
        }
    }

    void cornersStayJoined()
    {
        RoughOptions options;
        options.seed = 7;
        const QPainterPath path = RoughGenerator(options).line({0, 0}, {300, 40});
        QCOMPARE(QPointF(path.elementAt(0)), QPointF(0, 0));
        QCOMPARE(path.currentPosition(), QPointF(300, 40));
    }

    void noRoughnessIsStraight()
    {
        RoughOptions options;
        options.roughness = 0;
        const QPainterPath path = RoughGenerator(options).line({0, 10}, {300, 10});
        QCOMPARE(path.boundingRect().height(), 0.0);
    }

    void hachureStaysInside()
    {
        RoughOptions options;
        options.seed = 9;
        const QRectF box(0, 0, 200, 120);
        const QPainterPath path = RoughGenerator(options).hachure(QPolygonF(box));
        QVERIFY(path.elementCount() > 20);
        QVERIFY(box.adjusted(-5, -5, 5, 5).contains(path.boundingRect()));
    }

    void degenerateShapes()
    {
        const RoughOptions options;
        RoughGenerator(options).rectangle({});
        RoughGenerator(options).ellipse({});
        RoughGenerator(options).curve({});
        RoughGenerator(options).curve({{0, 0}});
        RoughGenerator(options).hachure({});
        QVERIFY(StrokeSmoother::path({}).isEmpty());
        QVERIFY(!StrokeSmoother::path({{1, 1}}).isEmpty());
    }

    void smoothing()
    {
        QList<QPointF> shaky;
        for (int i = 0; i <= 100; ++i)
            shaky << QPointF(i * 3, i % 2 ? 2 : -2);
        shaky.first().setY(0);
        shaky.last().setY(0);
        const QList<QPointF> smooth = StrokeSmoother::smooth(shaky);
        QCOMPARE(smooth.first(), shaky.first());
        QCOMPARE(smooth.last(), shaky.last());
        for (const QPointF &p : smooth)
            QVERIFY(std::abs(p.y()) < 0.7);
    }
};

QTEST_MAIN(TestRoughGenerator)
#include "tst_roughgenerator.moc"
