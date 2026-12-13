// Tests de la relecture de config.json et snippets.json : modifiés hors d'Inkwell (autre
// éditeur, script), ils sont relus d'eux-mêmes ; enregistrés dans Inkwell, une seule fois.

#include "app/MainWindow.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/SnippetLibrary.h"
#include "editor/Theme.h"

#include <QApplication>
#include <QFile>
#include <QSaveFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

void writeFile(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(bytes);
}

// Comme la plupart des éditeurs : fichier temporaire puis renommage (nouvel inode).
void replaceFile(const QString &path, const QByteArray &bytes)
{
    QSaveFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
    QVERIFY(f.commit());
}

QColor windowColor(const QString &theme)
{
    return Theme::byName(theme).applicationPalette().color(QPalette::Window);
}

} // namespace

class TestSettingsReload : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void configModifieeAuDehors()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, R"({"theme": "dracula"})");
        MainWindow window(path);
        QCOMPARE(window.config()->themeName(), QStringLiteral("dracula"));
        QVERIFY(windowColor(QStringLiteral("dracula")) != windowColor(QStringLiteral("nord")));

        // Écriture sur place.
        writeFile(path, R"({"theme": "nord"})");
        QTRY_COMPARE(window.config()->themeName(), QStringLiteral("nord"));
        QCOMPARE(QApplication::palette().color(QPalette::Window), windowColor(QStringLiteral("nord")));

        // Remplacement par renommage : le fichier reste suivi.
        replaceFile(path, R"({"theme": "github-light"})");
        QTRY_COMPARE(window.config()->themeName(), QStringLiteral("github-light"));
        replaceFile(path, R"({"theme": "dracula"})");
        QTRY_COMPARE(window.config()->themeName(), QStringLiteral("dracula"));
    }

    void configEnregistreeDansInkwellRelueUneFois()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        writeFile(path, R"({"theme": "dracula"})");
        MainWindow window(path);
        window.openFile(path);
        EditorTab *e = window.editorTabs()->currentEditor();
        QVERIFY(e);
        QSignalSpy spy(window.config(), &Config::changed);
        e->setText(QStringLiteral(R"({"theme": "nord"})"));
        QVERIFY(window.editorTabs()->save(e));
        QCOMPARE(spy.count(), 1);   // relue aussitôt
        QCOMPARE(window.config()->themeName(), QStringLiteral("nord"));
        QTest::qWait(400);          // l'événement disque de cet enregistrement passe
        QCOMPARE(spy.count(), 1);
    }

    void snippetsCreesAuDehors()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        MainWindow window(path);
        const QString snippets = window.snippets()->userPath();
        QVERIFY(!QFile::exists(snippets));
        writeFile(snippets, R"({"*": {"Essai": {"prefix": "zzessai", "body": "ok"}}})");
        QTRY_VERIFY(window.snippets()->matchBefore(QStringLiteral("python"), QStringLiteral("zzessai")));
    }
};

QTEST_MAIN(TestSettingsReload)
#include "tst_settingsreload.moc"
