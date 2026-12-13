// Tests d'EditorTabs : ouverture sans doublon, indicateur ●, confirmations de fermeture.

#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

QString makeFile(const QTemporaryDir &tmp, const QString &name, const QByteArray &data = "x\n")
{
    const QString path = tmp.filePath(name);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write(data);
    return path;
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

// Onglets dont les dialogues sont remplacés : jamais de fenêtre modale en test.
struct Fixture {
    EditorTabs tabs;
    EditorTabs::CloseChoice choice = EditorTabs::CloseChoice::Cancel;
    QString savePath;
    int asked = 0;

    Fixture()
    {
        tabs.setCloseAsker([this](EditorTab *) { ++asked; return choice; });
        tabs.setPathAsker([this](EditorTab *) { return savePath; });
    }
};

} // namespace

class TestEditorTabs : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void ouvertureSansDoublon()
    {
        QTemporaryDir tmp;
        const QString a = makeFile(tmp, QStringLiteral("a.txt"));
        const QString b = makeFile(tmp, QStringLiteral("b.txt"));
        Fixture f;
        EditorTab *ea = f.tabs.openFile(a);
        QVERIFY(ea);
        f.tabs.openFile(b);
        QCOMPARE(f.tabs.count(), 2);
        // Même fichier par un autre chemin : on retrouve l'onglet existant.
        EditorTab *again = f.tabs.openFile(tmp.path() + QStringLiteral("/./a.txt"));
        QCOMPARE(again, ea);
        QCOMPARE(f.tabs.count(), 2);
        QCOMPARE(f.tabs.currentEditor(), ea);
    }

    void echecDOuvertureSignale()
    {
        QTemporaryDir tmp;
        Fixture f;
        QSignalSpy spy(&f.tabs, &EditorTabs::errorOccurred);
        QVERIFY(!f.tabs.openFile(tmp.path()));   // un dossier
        QCOMPARE(spy.count(), 1);
        QCOMPARE(f.tabs.count(), 0);
    }

    void indicateurDeModification()
    {
        QTemporaryDir tmp;
        Fixture f;
        EditorTab *e = f.tabs.openFile(makeFile(tmp, QStringLiteral("a.txt")));
        QCOMPARE(f.tabs.tabText(0), QStringLiteral("a.txt"));
        e->append(QStringLiteral("y"));
        QCOMPARE(f.tabs.tabText(0), QStringLiteral("a.txt ●"));
        QVERIFY(f.tabs.save(e));
        QCOMPARE(f.tabs.tabText(0), QStringLiteral("a.txt"));
    }

    void sansTitreEnregistreSousUnNom()
    {
        QTemporaryDir tmp;
        Fixture f;
        EditorTab *e = f.tabs.newFile();
        QCOMPARE(f.tabs.tabText(0), QStringLiteral("sans titre"));
        e->setText(QStringLiteral("contenu"));

        f.savePath.clear();   // dialogue annulé
        QVERIFY(!f.tabs.save(e));
        QVERIFY(e->isUntitled());

        f.savePath = tmp.filePath(QStringLiteral("n.txt"));
        QVERIFY(f.tabs.save(e));
        QCOMPARE(f.tabs.tabText(0), QStringLiteral("n.txt"));
        QCOMPARE(readFile(f.savePath), QByteArray("contenu"));
    }

    void enregistrerSousUnFichierDejaOuvertRefuse()
    {
        QTemporaryDir tmp;
        Fixture f;
        const QString a = makeFile(tmp, QStringLiteral("a.txt"), "a");
        f.tabs.openFile(a);
        EditorTab *n = f.tabs.newFile();
        n->setText(QStringLiteral("autre"));
        QSignalSpy spy(&f.tabs, &EditorTabs::errorOccurred);
        f.savePath = a;
        QVERIFY(!f.tabs.saveAs(n));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(readFile(a), QByteArray("a"));
    }

    void fermerUnFichierNonModifieSansQuestion()
    {
        QTemporaryDir tmp;
        Fixture f;
        f.tabs.openFile(makeFile(tmp, QStringLiteral("a.txt")));
        QVERIFY(f.tabs.closeCurrentTab());
        QCOMPARE(f.asked, 0);
        QCOMPARE(f.tabs.count(), 0);
    }

    void fermerUnFichierModifie_data()
    {
        QTest::addColumn<int>("choice");
        QTest::addColumn<bool>("closed");
        QTest::addColumn<QByteArray>("onDisk");
        QTest::newRow("annuler") << int(EditorTabs::CloseChoice::Cancel) << false << QByteArray("x\n");
        QTest::newRow("abandonner") << int(EditorTabs::CloseChoice::Discard) << true << QByteArray("x\n");
        QTest::newRow("enregistrer") << int(EditorTabs::CloseChoice::Save) << true << QByteArray("x\ny");
    }

    void fermerUnFichierModifie()
    {
        QFETCH(int, choice);
        QFETCH(bool, closed);
        QFETCH(QByteArray, onDisk);
        QTemporaryDir tmp;
        Fixture f;
        const QString path = makeFile(tmp, QStringLiteral("a.txt"));
        EditorTab *e = f.tabs.openFile(path);
        e->append(QStringLiteral("y"));
        f.choice = EditorTabs::CloseChoice(choice);
        QCOMPARE(f.tabs.closeCurrentTab(), closed);
        QCOMPARE(f.asked, 1);
        QCOMPARE(f.tabs.count(), closed ? 0 : 1);
        QCOMPARE(readFile(path), onDisk);
    }

    void confirmationALaFermetureDeLaFenetre()
    {
        QTemporaryDir tmp;
        Fixture f;
        f.tabs.openFile(makeFile(tmp, QStringLiteral("a.txt")));
        EditorTab *b = f.tabs.openFile(makeFile(tmp, QStringLiteral("b.txt")));
        f.tabs.openFile(makeFile(tmp, QStringLiteral("c.txt")));
        QVERIFY(f.tabs.confirmCloseAll());   // rien de modifié
        QCOMPARE(f.asked, 0);

        b->append(QStringLiteral("z"));
        f.choice = EditorTabs::CloseChoice::Cancel;
        QVERIFY(!f.tabs.confirmCloseAll());
        QCOMPARE(f.asked, 1);
        QCOMPARE(f.tabs.currentEditor(), b);   // l'onglet concerné est montré

        f.choice = EditorTabs::CloseChoice::Discard;
        QVERIFY(f.tabs.confirmCloseAll());
        QCOMPARE(f.tabs.count(), 3);   // la confirmation ne ferme rien
    }

    void titreSuitLOngletCourant()
    {
        QTemporaryDir tmp;
        Fixture f;
        QSignalSpy spy(&f.tabs, &EditorTabs::currentEditorChanged);
        EditorTab *a = f.tabs.openFile(makeFile(tmp, QStringLiteral("a.txt")));
        QVERIFY(spy.count() >= 1);
        spy.clear();
        a->append(QStringLiteral("y"));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).value<EditorTab *>(), a);
        spy.clear();
        QVERIFY(f.tabs.closeTab(0) == false);   // choix par défaut du montage : annuler
        f.choice = EditorTabs::CloseChoice::Discard;
        QVERIFY(f.tabs.closeTab(0));
        QVERIFY(!spy.isEmpty());
        QCOMPARE(spy.last().at(0).value<EditorTab *>(), nullptr);
    }
};

QTEST_MAIN(TestEditorTabs)
#include "tst_editortabs.moc"
