// Tests de la surveillance des fichiers : FileWatcher seul, puis avec les onglets
// (FileSyncController + DiskChangeBar) : rechargement, conflit, suppression, nos propres
// enregistrements ignorés.

#include "app/FileSyncController.h"
#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"
#include "editor/EditorTabs.h"
#include "project/FileWatcher.h"
#include "ui/DiskChangeBar.h"

#include <QFile>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

constexpr int Delay = 20;     // regroupement des événements en test
constexpr int Quiet = 400;    // attente pour vérifier qu'il ne se passe rien

// Écriture directe (même inode), comme `echo > fichier`.
void writeDirect(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(data);
}

// Écriture par renommage (nouvel inode), comme QSaveFile, vim ou git.
void writeAtomic(const QString &path, const QByteArray &data)
{
    QSaveFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
    QVERIFY(f.commit());
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

struct Fixture {
    QTemporaryDir tmp;
    EditorTabs tabs;
    EditorColumns columns{&tabs};
    DiskChangeBar bar;
    FileSyncController sync{&columns, &bar};

    Fixture()
    {
        sync.watcher()->setDelay(Delay);
        tabs.setCloseAsker([](EditorTab *) { return EditorTabs::CloseChoice::Discard; });
    }
    QString file(const QString &name, const QByteArray &data)
    {
        const QString path = tmp.filePath(name);
        QFile f(path);
        if (f.open(QIODevice::WriteOnly))
            f.write(data);
        return EditorTab::normalizedPath(path);
    }
};

} // namespace

class TestFileWatcher : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // --- FileWatcher seul ---

    void externalChangeIsSignalled()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("a.txt");
        writeDirect(path, "un\n");
        FileWatcher w;
        w.setDelay(Delay);
        w.watch(path);
        QSignalSpy changed(&w, &FileWatcher::fileChanged);

        writeDirect(path, "deux\n");
        QTRY_COMPARE(changed.count(), 1);
        QCOMPARE(changed.at(0).at(0).toString(), path);
        QCOMPARE(w.reference(path), FileWatcher::fingerprint("deux\n"));
    }

    void sameContentIsIgnored()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("a.txt");
        writeDirect(path, "un\n");
        FileWatcher w;
        w.setDelay(Delay);
        w.watch(path);
        QSignalSpy changed(&w, &FileWatcher::fileChanged);

        writeDirect(path, "un\n");   // touché, contenu identique
        QTest::qWait(Quiet);
        QCOMPARE(changed.count(), 0);
    }

    // Comme après un enregistrement d'Inkwell : écriture par QSaveFile, puis watch()
    // refait la référence. Rien n'est signalé, et le fichier (nouvel inode) reste suivi.
    void ownAtomicSaveIsIgnoredAndRearmed()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("a.txt");
        writeDirect(path, "un\n");
        FileWatcher w;
        w.setDelay(Delay);
        w.watch(path);
        QSignalSpy changed(&w, &FileWatcher::fileChanged);
        QSignalSpy removed(&w, &FileWatcher::fileRemoved);

        writeAtomic(path, "à moi\n");
        w.watch(path);
        QTest::qWait(Quiet);
        QCOMPARE(changed.count(), 0);
        QCOMPARE(removed.count(), 0);

        writeDirect(path, "d'ailleurs\n");   // l'ancien inode n'est plus là : réarmé ?
        QTRY_COMPARE(changed.count(), 1);
        writeAtomic(path, "encore\n");
        QTRY_COMPARE(changed.count(), 2);
        writeDirect(path, "et encore\n");
        QTRY_COMPARE(changed.count(), 3);
    }

    void removeRestoreAndRecreate()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("a.txt");
        writeDirect(path, "un\n");
        FileWatcher w;
        w.setDelay(Delay);
        w.watch(path);
        QSignalSpy changed(&w, &FileWatcher::fileChanged);
        QSignalSpy removed(&w, &FileWatcher::fileRemoved);
        QSignalSpy restored(&w, &FileWatcher::fileRestored);

        QVERIFY(QFile::remove(path));
        QTRY_COMPARE(removed.count(), 1);

        writeDirect(path, "un\n");   // même contenu : retour à la normale
        QTRY_COMPARE(restored.count(), 1);
        QCOMPARE(changed.count(), 0);

        QVERIFY(QFile::remove(path));
        QTRY_COMPARE(removed.count(), 2);
        writeDirect(path, "autre\n");
        QTRY_COMPARE(changed.count(), 1);

        // Renommé ailleurs : disparu aussi.
        QVERIFY(QFile::rename(path, tmp.filePath("b.txt")));
        QTRY_COMPARE(removed.count(), 3);
    }

    void unwatchStopsSignals()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath("a.txt");
        writeDirect(path, "un\n");
        FileWatcher w;
        w.setDelay(Delay);
        w.watch(path);
        w.unwatch(path);
        QVERIFY(!w.isWatching(path));
        QSignalSpy changed(&w, &FileWatcher::fileChanged);
        writeDirect(path, "deux\n");
        QTest::qWait(Quiet);
        QCOMPARE(changed.count(), 0);
    }

    // --- Avec les onglets ---

    void unmodifiedEditorIsReloaded()
    {
        Fixture f;
        const QString path = f.file("a.txt", "ligne 1\nligne 2\nligne 3\n");
        EditorTab *e = f.tabs.openFile(path);
        QVERIFY(e);
        e->setCursorPosition(1, 3);

        writeDirect(path, "ligne 1\nLIGNE 2\nligne 3\n");
        QTRY_COMPARE(e->text(), QStringLiteral("ligne 1\nLIGNE 2\nligne 3\n"));
        QVERIFY(!e->isModified());
        QCOMPARE(e->diskState(), EditorTab::DiskState::Synced);
        int line = 0, index = 0;
        e->getCursorPosition(&line, &index);
        QCOMPARE(line, 1);
        QCOMPARE(index, 3);
        QVERIFY(f.bar.isHidden());

        // Le rechargement s'annule : on retrouve l'ancienne version.
        e->undo();
        QCOMPARE(e->text(), QStringLiteral("ligne 1\nligne 2\nligne 3\n"));
        QVERIFY(e->isModified());
    }

    void modifiedEditorShowsConflict()
    {
        Fixture f;
        const QString path = f.file("a.txt", "un\n");
        EditorTab *e = f.tabs.openFile(path);
        f.bar.setEditor(e);
        e->insertAt(QStringLiteral("mien "), 0, 0);
        QVERIFY(e->isModified());

        writeAtomic(path, "disque\n");
        QTRY_COMPARE(e->diskState(), EditorTab::DiskState::Changed);
        QCOMPARE(e->text(), QStringLiteral("mien un\n"));   // rien d'écrasé
        QVERIFY(!f.bar.isHidden());
        QVERIFY(f.bar.text().contains("a.txt"));

        // « Garder la mienne » : bandeau fermé, modifications toujours là.
        f.bar.secondaryButton()->click();
        QCOMPARE(e->diskState(), EditorTab::DiskState::Synced);
        QVERIFY(f.bar.isHidden());
        QVERIFY(e->isModified());

        // Nouveau changement, puis « Recharger ».
        writeDirect(path, "disque 2\n");
        QTRY_COMPARE(e->diskState(), EditorTab::DiskState::Changed);
        f.bar.primaryButton()->click();
        QCOMPARE(e->text(), QStringLiteral("disque 2\n"));
        QVERIFY(!e->isModified());
        QCOMPARE(e->diskState(), EditorTab::DiskState::Synced);
        e->undo();   // la version de l'éditeur n'est pas perdue
        QCOMPARE(e->text(), QStringLiteral("mien un\n"));
    }

    void diskMatchingEditorClearsModified()
    {
        Fixture f;
        const QString path = f.file("a.txt", "un\n");
        EditorTab *e = f.tabs.openFile(path);
        e->setText(QStringLiteral("deux\n"));
        QVERIFY(e->isModified());
        writeDirect(path, "deux\n");
        QTRY_VERIFY(!e->isModified());
        QCOMPARE(e->diskState(), EditorTab::DiskState::Synced);
    }

    void ownSaveTriggersNothing()
    {
        Fixture f;
        const QString path = f.file("a.txt", "un\n");
        EditorTab *e = f.tabs.openFile(path);
        QSignalSpy changed(f.sync.watcher(), &FileWatcher::fileChanged);
        QSignalSpy removed(f.sync.watcher(), &FileWatcher::fileRemoved);
        for (int i = 0; i < 3; ++i) {
            e->insertAt(QStringLiteral("x"), 0, 0);
            QVERIFY(f.tabs.save(e));
        }
        QTest::qWait(Quiet);
        QCOMPARE(changed.count(), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(e->diskState(), EditorTab::DiskState::Synced);

        // Toujours surveillé après les renommages de QSaveFile.
        writeDirect(path, "dehors\n");
        QTRY_COMPARE(e->text(), QStringLiteral("dehors\n"));
    }

    void removedFileIsMarkedAndCanBeSaved()
    {
        Fixture f;
        const QString path = f.file("a.txt", "un\n");
        EditorTab *e = f.tabs.openFile(path);
        f.bar.setEditor(e);

        QVERIFY(QFile::remove(path));
        QTRY_COMPARE(e->diskState(), EditorTab::DiskState::Removed);
        QVERIFY(f.tabs.tabText(f.tabs.indexOf(e)).contains(QStringLiteral("supprimé")));
        QVERIFY(!f.bar.isHidden());
        QCOMPARE(e->text(), QStringLiteral("un\n"));   // le texte reste

        // « Enregistrer » recrée le fichier.
        f.bar.primaryButton()->click();
        QCOMPARE(readFile(path), QByteArray("un\n"));
        QCOMPARE(e->diskState(), EditorTab::DiskState::Synced);
        QVERIFY(!f.tabs.tabText(f.tabs.indexOf(e)).contains(QStringLiteral("supprimé")));
        QVERIFY(f.bar.isHidden());
        QTest::qWait(Quiet);
        QCOMPARE(e->diskState(), EditorTab::DiskState::Synced);
    }

    void removedThenRestored()
    {
        Fixture f;
        const QString path = f.file("a.txt", "un\n");
        EditorTab *e = f.tabs.openFile(path);
        QVERIFY(QFile::remove(path));
        QTRY_COMPARE(e->diskState(), EditorTab::DiskState::Removed);
        writeDirect(path, "un\n");   // git checkout, annulation d'une suppression…
        QTRY_COMPARE(e->diskState(), EditorTab::DiskState::Synced);
    }

    void closeFromBar()
    {
        Fixture f;
        const QString path = f.file("a.txt", "un\n");
        EditorTab *e = f.tabs.openFile(path);
        f.bar.setEditor(e);
        QVERIFY(QFile::remove(path));
        QTRY_COMPARE(e->diskState(), EditorTab::DiskState::Removed);
        f.bar.secondaryButton()->click();
        QCOMPARE(f.tabs.count(), 0);
    }

    void saveAsFollowsNewPath()
    {
        Fixture f;
        const QString oldPath = f.file("a.txt", "un\n");
        const QString newPath = EditorTab::normalizedPath(f.tmp.filePath("b.txt"));
        f.tabs.setPathAsker([&](EditorTab *) { return newPath; });
        EditorTab *e = f.tabs.openFile(oldPath);
        QVERIFY(f.tabs.saveAs(e));
        QVERIFY(!f.sync.watcher()->isWatching(oldPath));
        QVERIFY(f.sync.watcher()->isWatching(newPath));

        writeDirect(oldPath, "ancien\n");   // plus suivi
        writeDirect(newPath, "nouveau\n");
        QTRY_COMPARE(e->text(), QStringLiteral("nouveau\n"));
    }

    void closedTabIsUnwatched()
    {
        Fixture f;
        const QString path = f.file("a.txt", "un\n");
        f.tabs.openFile(path);
        QVERIFY(f.sync.watcher()->isWatching(path));
        QVERIFY(f.tabs.closeCurrentTab());
        QTRY_VERIFY(!f.sync.watcher()->isWatching(path));
    }
};

QTEST_MAIN(TestFileWatcher)
#include "tst_filewatcher.moc"
