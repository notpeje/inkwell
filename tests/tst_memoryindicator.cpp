// Tests de MemoryIndicator : mesure, format, couleur estompée, présence dans la fenêtre.

#include "app/MainWindow.h"
#include "ui/MemoryIndicator.h"

#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>

class TestMemoryIndicator : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void mesure()
    {
        const qint64 bytes = MemoryIndicator::residentBytes();
        QVERIFY(bytes > 1024 * 1024);           // au moins 1 Mo pour un processus Qt
        QVERIFY(bytes < 4LL * 1024 * 1024 * 1024);
        // Allouer et toucher 64 Mo : la mesure suit.
        QByteArray block(64 * 1024 * 1024, 'x');
        QVERIFY(MemoryIndicator::residentBytes() > bytes + 32 * 1024 * 1024);
        QCOMPARE(block.at(1000), 'x');
    }

    void format()
    {
        QLocale::setDefault(QLocale(QLocale::French));
        QCOMPARE(MemoryIndicator::format(38 * 1024 * 1024 + 300 * 1024), QStringLiteral("38 Mo"));
        QCOMPARE(MemoryIndicator::format(1536LL * 1024 * 1024), QStringLiteral("1,5 Go"));
    }

    void discret()
    {
        MemoryIndicator m;
        QVERIFY(m.text().endsWith(QLatin1String(" Mo")));
        // Couleur entre celle du texte et celle du fond.
        const QColor text = QPalette().color(QPalette::WindowText);
        const QColor back = QPalette().color(QPalette::Window);
        const int l = m.palette().color(QPalette::WindowText).lightness();
        QVERIFY(l > std::min(text.lightness(), back.lightness()));
        QVERIFY(l < std::max(text.lightness(), back.lightness()));
    }

    void dansLaBarreDEtat()
    {
        QTemporaryDir tmp;
        MainWindow window(tmp.filePath(QStringLiteral("config.json")));
        auto *m = window.statusBar()->findChild<MemoryIndicator *>();
        QVERIFY(m);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(m->isVisible());
        QVERIFY(!m->text().isEmpty());
        // Version, juste à côté.
        auto *version = window.statusBar()->findChild<StatusItem *>(QStringLiteral("version"));
        QVERIFY(version && version->isVisible());
        QCOMPARE(version->text(), QStringLiteral("v" IK_VERSION));
    }
};

QTEST_MAIN(TestMemoryIndicator)
#include "tst_memoryindicator.moc"
