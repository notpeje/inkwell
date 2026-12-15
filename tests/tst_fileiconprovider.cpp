// Tests de FileIconProvider : clé par type de fichier, icônes dessinées, cache, branchement
// sur l'arborescence.

#include "project/FileIconProvider.h"
#include "project/FileTree.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

namespace {

// Nombre de pixels visibles et couleur moyenne de l'icône.
std::pair<int, QColor> inspect(const QIcon &icon)
{
    const QImage image = icon.pixmap(32, 32).toImage().convertToFormat(QImage::Format_ARGB32);
    int count = 0;
    long r = 0, g = 0, b = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor c = image.pixelColor(x, y);
            if (c.alpha() > 100) {
                ++count;
                r += c.red();
                g += c.green();
                b += c.blue();
            }
        }
    }
    if (count == 0)
        return {0, QColor()};
    return {count, QColor(int(r / count), int(g / count), int(b / count))};
}

} // namespace

class TestFileIconProvider : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void cles()
    {
        QTemporaryDir tmp;
        QDir(tmp.path()).mkdir(QStringLiteral("sous"));
        auto key = [&tmp](const char *name) {
            return FileIconProvider::iconKey(QFileInfo(tmp.filePath(QString::fromUtf8(name))));
        };
        QCOMPARE(key("sous"), QStringLiteral("folder"));
        QCOMPARE(key("a.py"), QStringLiteral("file"));
        QCOMPARE(key("CMakeLists.txt"), QStringLiteral("file"));
        QCOMPARE(key("x.HPP"), QStringLiteral("file"));
        QCOMPARE(key("logo.svg"), QStringLiteral("image"));   // image avant XML
        QCOMPARE(key("photo.JPG"), QStringLiteral("image"));
        QCOMPARE(key("notes.txt"), QStringLiteral("file"));
        QCOMPARE(key("LICENSE"), QStringLiteral("file"));
    }

    void iconesDessinees()
    {
        FileIconProvider provider;
        QTemporaryDir tmp;
        // Sobres : grises, la ligne choisie prend la couleur d'accent.
        QPalette palette;
        palette.setColor(QPalette::WindowText, Qt::white);
        palette.setColor(QPalette::Accent, QColor(0x2060ff));
        QGuiApplication::setPalette(palette);
        const QIcon file = provider.icon(QFileInfo(tmp.filePath(QStringLiteral("a.py"))));
        const auto [count, color] = inspect(file);
        QVERIFY(count > 10);
        QVERIFY(color.saturation() < 20);
        const QColor chosen = file.pixmap(32, 32, QIcon::Selected).toImage().pixelColor(8, 16);
        QVERIFY(chosen.blue() > chosen.red() + 50);
        QVERIFY(inspect(provider.icon(QFileInfo(tmp.path()))).first > 10);                       // dossier
        QVERIFY(inspect(provider.icon(QFileInfo(tmp.filePath(QStringLiteral("x.txt"))))).first > 10);
        QVERIFY(inspect(provider.icon(QAbstractFileIconProvider::Folder)).first > 10);
        // Nette en grand aussi (dessin vectoriel).
        QVERIFY(!provider.icon(QAbstractFileIconProvider::File).pixmap(128, 128).isNull());
    }

    void cache()
    {
        FileIconProvider provider;
        QTemporaryDir tmp;
        const QIcon a = provider.icon(QFileInfo(tmp.filePath(QStringLiteral("a.py"))));
        const QIcon b = provider.icon(QFileInfo(tmp.filePath(QStringLiteral("b.py"))));
        QCOMPARE(a.cacheKey(), b.cacheKey());
        QVERIFY(a.cacheKey() != provider.icon(QFileInfo(tmp.filePath(QStringLiteral("c.png")))).cacheKey());
    }

    void brancheSurLArbre()
    {
        QTemporaryDir tmp;
        QFile f(tmp.filePath(QStringLiteral("main.py")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.close();
        FileTree tree;
        QVERIFY(dynamic_cast<const FileIconProvider *>(tree.fileModel()->iconProvider()));
        tree.setRootPath(tmp.path());
        const QModelIndex index = tree.fileModel()->index(f.fileName());
        QTRY_VERIFY(!tree.fileModel()->data(index, Qt::DecorationRole).value<QIcon>().isNull());
    }
};

QTEST_MAIN(TestFileIconProvider)
#include "tst_fileiconprovider.moc"
