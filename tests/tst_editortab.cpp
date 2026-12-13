// Tests d'EditorTab : chargement, enregistrement, état modifié.

#include "editor/EditorTab.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

} // namespace

class TestEditorTab : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void chargeUnFichierExistant()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("é.txt"));
        writeFile(path, "bonjour\nété\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QCOMPARE(tab.text(), QStringLiteral("bonjour\nété\n"));
        QVERIFY(!tab.isModified());
        QVERIFY(!tab.isUntitled());
        QCOMPARE(tab.filePath(), EditorTab::normalizedPath(path));
        QCOMPARE(tab.displayName(), QStringLiteral("é.txt"));
        QCOMPARE(tab.eolMode(), QsciScintilla::EolUnix);
    }

    void fichierAbsentDonneUnEditeurVide()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("nouveau.py"));
        EditorTab tab;
        QVERIFY(tab.load(path));
        QVERIFY(tab.text().isEmpty());
        QVERIFY(!tab.isModified());
        QCOMPARE(tab.filePath(), EditorTab::normalizedPath(path));
        // Créé au premier enregistrement.
        tab.setText(QStringLiteral("x = 1\n"));
        QVERIFY(tab.save());
        QCOMPARE(readFile(path), QByteArray("x = 1\n"));
    }

    void fichierIllisibleEchoueSansRienChanger()
    {
        QTemporaryDir tmp;
        EditorTab tab;
        QString error;
        // Un dossier ne s'ouvre pas comme un fichier.
        QVERIFY(!tab.load(tmp.path(), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(tab.isUntitled());
    }

    void modificationPuisEnregistrement()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("a.txt"));
        writeFile(path, "a\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QSignalSpy spy(&tab, &QsciScintilla::modificationChanged);

        tab.append(QStringLiteral("b\n"));
        QVERIFY(tab.isModified());
        QCOMPARE(spy.count(), 1);

        QVERIFY(tab.save());
        QVERIFY(!tab.isModified());
        QCOMPARE(spy.count(), 2);
        QCOMPARE(readFile(path), QByteArray("a\nb\n"));
    }

    void annulerRevientALEtatNonModifie()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("a.txt"));
        writeFile(path, "a\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QVERIFY(!tab.isUndoAvailable());   // le chargement lui-même ne s'annule pas
        // Frappe réelle (append() de QScintilla vide l'historique d'annulation).
        QTest::keyClicks(&tab, QStringLiteral("b"));
        QVERIFY(tab.isModified());
        tab.undo();
        QVERIFY(!tab.isModified());
        QCOMPARE(tab.text(), QStringLiteral("a\n"));
    }

    void sansTitreNePeutPasEnregistrerSansNom()
    {
        EditorTab tab;
        QVERIFY(tab.isUntitled());
        QCOMPARE(tab.displayName(), QStringLiteral("sans titre"));
        tab.setText(QStringLiteral("x"));
        QString error;
        QVERIFY(!tab.save(&error));
        QVERIFY(!error.isEmpty());
        QVERIFY(tab.isModified());
    }

    void enregistrerSousChangeLeChemin()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("b.md"));
        EditorTab tab;
        QSignalSpy spy(&tab, &EditorTab::filePathChanged);
        tab.setText(QStringLiteral("# titre\n"));
        QVERIFY(tab.saveAs(path));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(tab.filePath(), EditorTab::normalizedPath(path));
        QCOMPARE(tab.displayName(), QStringLiteral("b.md"));
        QVERIFY(!tab.isModified());
        QCOMPARE(readFile(path), QByteArray("# titre\n"));
    }

    void echecDEnregistrementGardeLEtatModifie()
    {
        QTemporaryDir tmp;
        EditorTab tab;
        tab.setText(QStringLiteral("x"));
        QString error;
        QVERIFY(!tab.saveAs(tmp.filePath(QStringLiteral("absent/f.txt")), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(tab.isModified());
        QVERIFY(tab.isUntitled());
    }

    void finsDeLigneWindowsConservees()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("w.txt"));
        writeFile(path, "a\r\nb\r\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QCOMPARE(tab.eolMode(), QsciScintilla::EolWindows);
        QVERIFY(tab.save());
        QCOMPARE(readFile(path), QByteArray("a\r\nb\r\n"));
    }
};

QTEST_MAIN(TestEditorTab)
#include "tst_editortab.moc"
