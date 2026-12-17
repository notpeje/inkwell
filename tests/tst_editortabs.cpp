// Tests d'EditorTabs : ouverture sans doublon, indicateur ●, confirmations de fermeture.

#include "app/MemoryTrimmer.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"

#include <QApplication>
#include <QFile>
#include <QKeyEvent>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextDocument>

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

    // Nom de fichier qui ressemble à du HTML : infobulle de l'onglet en texte brut.
    void infobulleEnTexteBrut()
    {
        QTemporaryDir tmp;
        const QString path = makeFile(tmp, QStringLiteral("<img src=x.png>.txt"));
        Fixture f;
        QVERIFY(f.tabs.openFile(path));
        const QString tip = f.tabs.tabToolTip(0);
        QVERIFY2(!Qt::mightBeRichText(tip) || tip.contains(QStringLiteral("&lt;img")), qPrintable(tip));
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

    void memoireRendueApresFermeture()
    {
        EditorTabs tabs;
        MemoryTrimmer trimmer;
        trimmer.watch(&tabs);
        QSignalSpy spy(&trimmer, &MemoryTrimmer::trimmed);
        for (int i = 0; i < 3; ++i)
            tabs.newFile();
        while (tabs.count() > 0)
            QVERIFY(tabs.closeTab(0));
        QVERIFY(spy.isEmpty());   // pas pendant la fermeture
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, MemoryTrimmer::Delay * 3);   // une fois pour toutes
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

    void ordreDUtilisation()
    {
        Fixture f;
        EditorTab *a = f.tabs.newFile();
        EditorTab *b = f.tabs.newFile();
        EditorTab *c = f.tabs.newFile();
        QCOMPARE(f.tabs.recentEditors(), (QList<EditorTab *>{c, b, a}));
        f.tabs.setCurrentWidget(a);
        QCOMPARE(f.tabs.recentEditors(), (QList<EditorTab *>{a, c, b}));

        // Un parcours : la liste reste figée tant qu'il dure.
        f.tabs.showNextRecentTab();
        QCOMPARE(f.tabs.currentEditor(), c);
        f.tabs.showNextRecentTab();
        QCOMPARE(f.tabs.currentEditor(), b);
        f.tabs.showNextRecentTab();
        QCOMPARE(f.tabs.currentEditor(), a);   // en boucle
        f.tabs.showPreviousRecentTab();
        QCOMPARE(f.tabs.currentEditor(), b);
        QCOMPARE(f.tabs.recentEditors(), (QList<EditorTab *>{a, c, b}));
        f.tabs.endRecentCycle();
        QCOMPARE(f.tabs.recentEditors(), (QList<EditorTab *>{b, a, c}));

        // Deux parcours d'un pas : aller-retour entre les deux derniers onglets.
        f.tabs.showNextRecentTab();
        f.tabs.endRecentCycle();
        QCOMPARE(f.tabs.currentEditor(), a);
        f.tabs.showNextRecentTab();
        f.tabs.endRecentCycle();
        QCOMPARE(f.tabs.currentEditor(), b);

        // ctrl-shift-tab part du plus ancien.
        f.tabs.showPreviousRecentTab();
        f.tabs.endRecentCycle();
        QCOMPARE(f.tabs.currentEditor(), c);
    }

    void ordreDUtilisationApresFermeture()
    {
        Fixture f;
        EditorTab *a = f.tabs.newFile();
        EditorTab *b = f.tabs.newFile();
        f.tabs.newFile();
        QVERIFY(f.tabs.closeCurrentTab());
        QVERIFY(!f.tabs.recentEditors().contains(nullptr));
        QCOMPARE(f.tabs.recentEditors().size(), 2);
        QCOMPARE(f.tabs.recentEditors().first(), f.tabs.currentEditor());
        f.tabs.setCurrentWidget(a);
        f.tabs.showNextRecentTab();
        QCOMPARE(f.tabs.currentEditor(), b);
        f.tabs.endRecentCycle();

        // Un seul onglet : rien à parcourir.
        QVERIFY(f.tabs.closeCurrentTab());
        f.tabs.showNextRecentTab();
        QCOMPARE(f.tabs.currentEditor(), a);
        f.tabs.endRecentCycle();
    }

    void parcoursFiniAuRelachementDeCtrl()
    {
        Fixture f;
        EditorTab *a = f.tabs.newFile();
        f.tabs.newFile();
        f.tabs.showNextRecentTab();
        QCOMPARE(f.tabs.currentEditor(), a);
        // Événements envoyés à la main : QTest relâcherait aussi les modificateurs.
        QKeyEvent shiftUp(QEvent::KeyRelease, Qt::Key_Shift, Qt::ControlModifier);
        QApplication::sendEvent(a, &shiftUp);   // shift relâché, ctrl encore tenu : continue
        QCOMPARE(f.tabs.recentEditors().first(), f.tabs.editorAt(1));
        QKeyEvent tabUp(QEvent::KeyRelease, Qt::Key_Tab, Qt::ControlModifier);
        QApplication::sendEvent(a, &tabUp);
        QCOMPARE(f.tabs.recentEditors().first(), f.tabs.editorAt(1));
        QKeyEvent ctrlUp(QEvent::KeyRelease, Qt::Key_Control, Qt::ControlModifier);
        QApplication::sendEvent(a, &ctrlUp);
        QCOMPARE(f.tabs.recentEditors().first(), a);
    }
};

QTEST_MAIN(TestEditorTabs)
#include "tst_editortabs.moc"
