// Tests de SessionStore, BackupStore et de leur branchement dans la fenêtre : onglets
// rouverts, textes non enregistrés retrouvés après la mort d'une fenêtre, rien de perdu.

#include "DiskFull.h"

#include "app/BackupStore.h"
#include "app/MainWindow.h"
#include "app/SessionStore.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"
#include "editor/EditorTabs.h"
#include "ui/NoticeBar.h"

#include <QDir>
#include <QFile>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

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
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

int backupDirs(const QString &state)
{
    return int(QDir(state + QStringLiteral("/backups")).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size());
}

} // namespace

class TestSession : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void sessionsParProjet()
    {
        QTemporaryDir tmp;
        const SessionStore store(tmp.filePath(QStringLiteral("state")));
        QVERIFY(store.last().project.isEmpty());
        const SessionStore::Session a{QStringLiteral("/p/a"), {{QStringLiteral("/p/a/x.py"), 3, 4}}, 0};
        const SessionStore::Session b{QStringLiteral("/p/b"), {}, -1};
        QVERIFY(store.save(a));
        QVERIFY(store.save(b));
        QCOMPARE(store.last(), b);
        QCOMPARE(store.session(QStringLiteral("/p/a")), a);
        QVERIFY(store.session(QStringLiteral("/inconnu")).files.isEmpty());
        QVERIFY(!(QFile::permissions(store.path()) & (QFile::ReadGroup | QFile::ReadOther)));
        SessionStore::Session two{QStringLiteral("/p/c"), {{QStringLiteral("/p/c/x.py"), 0, 0}, {QStringLiteral("/p/c/y.py"), 1, 2, true}}, 1, 0};
        QVERIFY(store.save(two));
        QCOMPARE(store.last(), two);
        // Format d'avant les colonnes : tout à gauche.
        writeFile(store.path(), R"({"sessions": [{"project": "/p/d", "current": 0, "files": [{"path": "/p/d/x", "line": 1, "column": 0}]}]})");
        QCOMPARE(store.last(), (SessionStore::Session{QStringLiteral("/p/d"), {{QStringLiteral("/p/d/x"), 1, 0, false}}, 0, -1}));
        writeFile(store.path(), "{abîmé");
        QVERIFY(store.last().project.isEmpty());
        QVERIFY(store.save(a));
        QCOMPARE(store.last(), a);
    }

    void fenetreRouvreSesColonnes()
    {
        QTemporaryDir tmp;
        const QString config = tmp.filePath(QStringLiteral("config.json"));
        const QString project = tmp.filePath(QStringLiteral("projet"));
        QVERIFY(QDir().mkpath(project));
        QStringList files;
        for (const char *name : {"a", "b", "c", "d"}) {
            files << project + QLatin1Char('/') + QLatin1String(name);
            writeFile(files.last(), "un\ndeux\n");
        }
        {
            MainWindow window(config);
            window.restoreSession(project);
            window.openFile(files.at(0));
            window.openFile(files.at(1));
            EditorColumns *columns = window.editorColumns();
            columns->openBeside(files.at(2));
            columns->openBeside(files.at(3));
            columns->show(columns->findEditor(files.at(2)));
            columns->show(columns->findEditor(files.at(0)));   // active : la gauche
            QVERIFY(window.close());
        }
        const auto names = [](const EditorTabs *tabs) {
            QStringList list;
            for (const EditorTab *e : tabs->editors())
                list << e->displayName();
            return list.join(QLatin1Char(' '));
        };
        {
            MainWindow window(config);
            window.restoreSession(project);
            EditorColumns *columns = window.editorColumns();
            QVERIFY(columns->right());
            QCOMPARE(names(columns->left()), QStringLiteral("a b"));
            QCOMPARE(names(columns->right()), QStringLiteral("c d"));
            QCOMPARE(columns->active(), columns->left());
            QCOMPARE(columns->left()->currentEditor()->displayName(), QStringLiteral("a"));
            QCOMPARE(columns->right()->currentEditor()->displayName(), QStringLiteral("c"));
        }
        // Fichiers de gauche disparus : une seule colonne.
        QVERIFY(QFile::remove(files.at(0)) && QFile::remove(files.at(1)));
        MainWindow window(config);
        window.restoreSession(project);
        QVERIFY(!window.editorColumns()->right());
        QCOMPARE(names(window.editorColumns()->left()), QStringLiteral("c d"));
    }

    void fenetreRouvreSesOnglets()
    {
        QTemporaryDir tmp;
        const QString config = tmp.filePath(QStringLiteral("config.json"));
        const QString project = tmp.filePath(QStringLiteral("projet"));
        QVERIFY(QDir().mkpath(project));
        const QString a = project + QStringLiteral("/a.py");
        const QString b = project + QStringLiteral("/b.py");
        const QString gone = project + QStringLiteral("/c.py");
        for (const QString &f : {a, b, gone})
            writeFile(f, "un\ndeux\ntrois\n");
        {
            MainWindow window(config);
            window.restoreSession(project);
            for (const QString &f : {a, b, gone})
                window.openFile(f);
            window.editorTabs()->setCurrentIndex(0);
            window.editorTabs()->currentEditor()->goTo(2, 1);
            QVERIFY(window.close());
        }
        QVERIFY(QFile::remove(gone));
        {
            MainWindow window(config);
            window.restoreSession({});   // dernier projet
            QCOMPARE(window.projectDir(), project);
            QCOMPARE(window.editorTabs()->count(), 2);
            QCOMPARE(window.editorTabs()->currentEditor()->filePath(), EditorTab::normalizedPath(a));
            int line = 0, column = 0;
            window.editorTabs()->currentEditor()->getCursorPosition(&line, &column);
            QCOMPARE(line, 2);
            QCOMPARE(column, 1);
        }
        // Lancé avec un fichier : la session du dossier n'est pas remplacée.
        {
            MainWindow window(config);
            window.openProject(project);
            window.openFile(b);
            QVERIFY(window.close());
        }
        QCOMPARE(SessionStore(tmp.filePath(QStringLiteral("state"))).session(project).files.size(), 3);
        // Désactivé.
        writeFile(config, R"({"editor": {"restoreSession": false}})");
        MainWindow window(config);
        window.restoreSession(project);
        QCOMPARE(window.projectDir(), project);
        QCOMPARE(window.editorTabs()->count(), 0);
    }

    void texteRetrouveApresUnArretBrutal()
    {
        QTemporaryDir tmp;
        const QString state = tmp.filePath(QStringLiteral("state"));
        const QString path = tmp.filePath(QStringLiteral("a.txt"));
        writeFile(path, "caf\xe9\n");
        {
            EditorTabs tabs;
            EditorColumns columns{&tabs};
            BackupStore store(state, &columns);
            tabs.openFile(path)->insertAt(QStringLiteral("mon "), 0, 0);
            tabs.newFile()->setText(QStringLiteral("brouillon"));
            store.flush();
            QCOMPARE(backupDirs(state), 1);
            QVERIFY(!(QFile::permissions(store.dir()) & (QFile::ReadGroup | QFile::ReadOther)));

            // Fenêtre vivante : une autre ne lui prend rien.
            EditorTabs others;
            EditorColumns otherColumns(&others);
            BackupStore other(state, &otherColumns);
            QVERIFY(other.findOrphans().isEmpty());
        }   // détruite sans finish() : comme un plantage
        QCOMPARE(readFile(path), QByteArray("caf\xe9\n"));
        {
            // Vues puis laissées de côté : reproposées ensuite.
            EditorTabs tabs;
            EditorColumns columns{&tabs};
            BackupStore store(state, &columns);
            QCOMPARE(store.findOrphans().size(), 2);
        }
        EditorTabs tabs;
        EditorColumns columns{&tabs};
        BackupStore store(state, &columns);
        QCOMPARE(store.findOrphans().size(), 2);
        QCOMPARE(store.restoreOrphans(), 2);
        QCOMPARE(tabs.count(), 2);
        EditorTab *e = tabs.findEditor(path);
        QVERIFY(e);
        QCOMPARE(e->text(), QStringLiteral("mon café\n"));
        QVERIFY(e->isModified());
        QCOMPARE(e->encoding(), TextEncoding::Id::Latin1);
        QCOMPARE(e->diskState(), EditorTab::DiskState::Synced);
        QCOMPARE(backupDirs(state), 1);   // recopiées chez nous, anciennes effacées
        e->undo();
        QCOMPARE(e->text(), QStringLiteral("café\n"));
        store.finish();
        QCOMPARE(backupDirs(state), 0);
    }

    void fichierChangeDepuisLaCopie()
    {
        QTemporaryDir tmp;
        const QString state = tmp.filePath(QStringLiteral("state"));
        const QString path = tmp.filePath(QStringLiteral("a.txt"));
        writeFile(path, "un\n");
        {
            EditorTabs tabs;
            EditorColumns columns{&tabs};
            BackupStore store(state, &columns);
            tabs.openFile(path)->setText(QStringLiteral("moi\n"));
            store.flush();
        }
        writeFile(path, "autre\n");
        EditorTabs tabs;
        EditorColumns columns{&tabs};
        BackupStore store(state, &columns);
        store.findOrphans();
        store.restoreOrphans();
        QCOMPARE(tabs.currentEditor()->text(), QStringLiteral("moi\n"));
        QCOMPARE(tabs.currentEditor()->diskState(), EditorTab::DiskState::Changed);
        QCOMPARE(readFile(path), QByteArray("autre\n"));
    }

    void copieEffaceeUneFoisEnregistre()
    {
        QTemporaryDir tmp;
        const QString state = tmp.filePath(QStringLiteral("state"));
        const QString path = tmp.filePath(QStringLiteral("a.txt"));
        writeFile(path, "un\n");
        EditorTabs tabs;
        EditorColumns columns{&tabs};
        BackupStore store(state, &columns);
        EditorTab *e = tabs.openFile(path);
        store.flush();
        QVERIFY(store.dir().isEmpty());   // rien de modifié : rien sur le disque
        e->insertAt(QStringLiteral("x"), 0, 0);
        store.flush();
        QCOMPARE(QDir(store.dir()).entryList({QStringLiteral("*.json")}).size(), 1);
        QVERIFY(tabs.save(e));
        store.flush();
        QVERIFY(QDir(store.dir()).entryList({QStringLiteral("*.json")}).isEmpty());
    }

    void bandeauDeLaFenetre()
    {
        QTemporaryDir tmp;
        const QString config = tmp.filePath(QStringLiteral("config.json"));
        const QString state = tmp.filePath(QStringLiteral("state"));
        {
            MainWindow window(config);
            window.offerRecovery();
            QVERIFY(window.recoveryBar()->isHidden());
        }
        {
            EditorTabs tabs;
            EditorColumns columns{&tabs};
            BackupStore store(state, &columns);   // détruite sans finish() : fenêtre morte
            tabs.newFile()->setText(QStringLiteral("perdu ?"));
            store.flush();
        }
        MainWindow window(config);
        window.offerRecovery();
        QVERIFY(!window.recoveryBar()->isHidden());
        window.recoveryBar()->primaryButton()->click();
        QVERIFY(window.recoveryBar()->isHidden());
        QCOMPARE(window.editorTabs()->currentEditor()->text(), QStringLiteral("perdu ?"));
        // Abandon choisi à la fermeture : plus rien à récupérer.
        window.editorTabs()->setCloseAsker([](EditorTab *) { return EditorTabs::CloseChoice::Discard; });
        QVERIFY(window.close());
        QCOMPARE(backupDirs(state), 0);
    }

    void disquePleinGardeLaCopie()
    {
        QTemporaryDir state;
        EditorTabs tabs;
        EditorColumns columns{&tabs};
        BackupStore store(state.path(), &columns);
        EditorTab *editor = tabs.newFile();
        editor->setText(QStringLiteral("travail"));
        store.flush();
        const auto copies = [&store] {
            QByteArrayList all;
            for (const QFileInfo &info : QDir(store.dir()).entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
                QFile f(info.filePath());
                if (f.open(QIODevice::ReadOnly))
                    all << f.readAll();
            }
            return all;
        };
        const QByteArrayList before = copies();
        QCOMPARE(before.size(), 1);
        editor->setText(QString(200000, QLatin1Char('x')));
        {
            const DiskFull full(1000);
            store.flush();
        }
        QVERIFY(copies() == before);
        editor->setText(QStringLiteral("place revenue"));
        store.flush();
        QCOMPARE(copies().size(), 1);
        QVERIFY(copies().first().contains("place revenue"));
    }
};

QTEST_MAIN(TestSession)
#include "tst_session.moc"
