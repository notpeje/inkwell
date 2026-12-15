// Tests de FileTree : un simple clic ouvre et ferme un dossier ; fichier courant mis en avant.

#include "project/FileTree.h"

#include <QDir>
#include <QFile>
#include <QFileSystemModel>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

class TestFileTree : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void simpleClicSurUnDossier()
    {
        QTemporaryDir tmp;
        QVERIFY(QDir(tmp.path()).mkpath(QStringLiteral("src/app")));
        FileTree tree;
        tree.resize(300, 300);
        tree.setRootPath(tmp.path());
        tree.show();
        QVERIFY(QTest::qWaitForWindowExposed(&tree));

        const QModelIndex src = tree.indexOf(tmp.filePath(QStringLiteral("src")));
        QTRY_VERIFY(tree.visualRect(src).isValid());
        QVERIFY(!tree.isExpanded(src));

        // Clic sur le nom (pas sur la flèche) : ouvert, puis refermé.
        const QPoint onName = tree.visualRect(src).center();
        QTest::mouseClick(tree.viewport(), Qt::LeftButton, {}, onName);
        QVERIFY(tree.isExpanded(src));
        QTest::mouseClick(tree.viewport(), Qt::LeftButton, {}, onName);
        QVERIFY(!tree.isExpanded(src));
    }

    // Seul le fichier de l'onglet courant est en pleine couleur.
    void fichierCourant()
    {
        QTemporaryDir tmp;
        for (const char *name : {"a.txt", "b.txt"}) {
            QFile f(tmp.filePath(QString::fromLatin1(name)));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        FileTree tree;
        tree.resize(300, 300);
        tree.setRootPath(tmp.path());
        tree.show();
        const QModelIndex a = tree.indexOf(tmp.filePath(QStringLiteral("a.txt")));
        QTRY_VERIFY(tree.visualRect(a).isValid());
        const QColor back = tree.palette().color(QPalette::Base);
        // Plus fort contraste de la ligne avec le fond.
        auto contrast = [&] {
            const QImage row = tree.viewport()->grab(tree.visualRect(a)).toImage();
            int best = 0;
            for (int y = 0; y < row.height(); ++y)
                for (int x = 24; x < row.width(); ++x)   // après l'icône
                    best = std::max(best, std::abs(row.pixelColor(x, y).lightness() - back.lightness()));
            return best;
        };
        const int quiet = contrast();
        QVERIFY(quiet > 0);
        tree.setCurrentFile(tmp.filePath(QStringLiteral("a.txt")));
        QVERIFY(contrast() > quiet);
        tree.setCurrentFile(tmp.filePath(QStringLiteral("b.txt")));
        QCOMPARE(contrast(), quiet);
    }
};

QTEST_MAIN(TestFileTree)
#include "tst_filetree.moc"
