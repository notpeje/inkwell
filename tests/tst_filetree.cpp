// Tests de FileTree : un simple clic ouvre et ferme un dossier.

#include "project/FileTree.h"

#include <QDir>
#include <QFileSystemModel>
#include <QTemporaryDir>
#include <QTest>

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

        const QModelIndex src = tree.fileModel()->index(tmp.filePath(QStringLiteral("src")));
        QTRY_VERIFY(tree.visualRect(src).isValid());
        QVERIFY(!tree.isExpanded(src));

        // Clic sur le nom (pas sur la flèche) : ouvert, puis refermé.
        const QPoint onName = tree.visualRect(src).center();
        QTest::mouseClick(tree.viewport(), Qt::LeftButton, {}, onName);
        QVERIFY(tree.isExpanded(src));
        QTest::mouseClick(tree.viewport(), Qt::LeftButton, {}, onName);
        QVERIFY(!tree.isExpanded(src));
    }
};

QTEST_MAIN(TestFileTree)
#include "tst_filetree.moc"
