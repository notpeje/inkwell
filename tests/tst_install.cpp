// Tests de l'installation (cmake --install) : binaire, fichier .desktop et icône.
//
// L'installation se fait une fois, dans un préfixe temporaire, avec --strip (comme le
// recommande le README). IK_BUILD_DIR et IK_CMAKE viennent de tests/CMakeLists.txt.

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QXmlStreamReader>

namespace {

// Lit le groupe [Desktop Entry] d'un fichier .desktop (clé → valeur).
QHash<QString, QString> readDesktopEntry(const QString &path)
{
    QHash<QString, QString> entry;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return entry;
    bool inGroup = false;
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        if (line.startsWith(QLatin1Char('['))) {
            inGroup = (line == QLatin1String("[Desktop Entry]"));
            continue;
        }
        const qsizetype eq = line.indexOf(QLatin1Char('='));
        if (inGroup && eq > 0)
            entry.insert(line.left(eq).trimmed(), line.mid(eq + 1).trimmed());
    }
    return entry;
}

} // namespace

class TestInstall : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_prefix;

    QString installed(const QString &relative) const { return m_prefix.filePath(relative); }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_prefix.isValid());
        QProcess cmake;
        cmake.setProcessChannelMode(QProcess::MergedChannels);
        cmake.start(QStringLiteral(IK_CMAKE),
                    {QStringLiteral("--install"), QStringLiteral(IK_BUILD_DIR),
                     QStringLiteral("--prefix"), m_prefix.path(), QStringLiteral("--strip")});
        QVERIFY(cmake.waitForFinished(60000));
        QVERIFY2(cmake.exitStatus() == QProcess::NormalExit && cmake.exitCode() == 0,
                 cmake.readAll().constData());
    }

    void installeLesTroisFichiers()
    {
        const QFileInfo bin(installed(QStringLiteral("bin/ik")));
        QVERIFY(bin.exists());
        QVERIFY(bin.isExecutable());
        QVERIFY(QFileInfo::exists(installed(QStringLiteral("share/applications/inkwell.desktop"))));
        QVERIFY(QFileInfo::exists(
            installed(QStringLiteral("share/icons/hicolor/scalable/apps/inkwell.svg"))));
    }

    void binaireInstalleDemarre()
    {
        QProcess ik;
        ik.start(installed(QStringLiteral("bin/ik")), {QStringLiteral("--version")});
        QVERIFY(ik.waitForFinished(10000));
        QCOMPARE(ik.exitCode(), 0);
        QVERIFY(QString::fromUtf8(ik.readAllStandardOutput()).contains(QStringLiteral(IK_VERSION)));
    }

    void fichierDesktopCoherent()
    {
        const auto entry =
            readDesktopEntry(installed(QStringLiteral("share/applications/inkwell.desktop")));
        QCOMPARE(entry.value(QStringLiteral("Type")), QStringLiteral("Application"));
        QCOMPARE(entry.value(QStringLiteral("Name")), QStringLiteral("Inkwell"));
        // Le menu lance « ik » avec les fichiers choisis.
        QCOMPARE(entry.value(QStringLiteral("Exec")), QStringLiteral("ik %F"));
        QCOMPARE(entry.value(QStringLiteral("Terminal")), QStringLiteral("false"));
        // L'icône nommée est bien celle installée dans hicolor.
        const QString icon = entry.value(QStringLiteral("Icon"));
        QVERIFY(QFileInfo::exists(
            installed(QStringLiteral("share/icons/hicolor/scalable/apps/%1.svg").arg(icon))));
        // Classe de fenêtre = nom du .desktop (QApplication::setDesktopFileName("inkwell")).
        QCOMPARE(entry.value(QStringLiteral("StartupWMClass")), QStringLiteral("inkwell"));
        const QStringList categories =
            entry.value(QStringLiteral("Categories")).split(QLatin1Char(';'), Qt::SkipEmptyParts);
        QVERIFY(categories.contains(QStringLiteral("Development")));
        QVERIFY(categories.contains(QStringLiteral("TextEditor")));
        const QStringList mime =
            entry.value(QStringLiteral("MimeType")).split(QLatin1Char(';'), Qt::SkipEmptyParts);
        QVERIFY(mime.contains(QStringLiteral("text/plain")));
    }

    void fichierDesktopValide()
    {
        const QString validator = QStandardPaths::findExecutable(QStringLiteral("desktop-file-validate"));
        if (validator.isEmpty())
            QSKIP("desktop-file-validate absent (paquet desktop-file-utils)");
        QProcess p;
        p.setProcessChannelMode(QProcess::MergedChannels);
        p.start(validator, {installed(QStringLiteral("share/applications/inkwell.desktop"))});
        QVERIFY(p.waitForFinished(10000));
        const QString out = QString::fromUtf8(p.readAll());
        QVERIFY2(p.exitCode() == 0, qPrintable(out));
        QVERIFY2(!out.contains(QStringLiteral("error")), qPrintable(out));
    }

    void iconeSvgBienFormee()
    {
        QFile svg(installed(QStringLiteral("share/icons/hicolor/scalable/apps/inkwell.svg")));
        QVERIFY(svg.open(QIODevice::ReadOnly));
        QXmlStreamReader xml(&svg);
        QVERIFY(xml.readNextStartElement());
        QCOMPARE(xml.name(), QStringLiteral("svg"));
        QVERIFY(xml.attributes().hasAttribute(QStringLiteral("viewBox")));
        while (!xml.atEnd())
            xml.readNext();
        QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
    }
};

QTEST_GUILESS_MAIN(TestInstall)
#include "tst_install.moc"
