// Tests des popups de recherche floue dans la fenêtre : ctrl-p (FileFinder) sur l'index du
// projet, « nom:ligne », ctrl-b (onglets ouverts, le précédent en tête), palette de
// commandes (titre, identifiant, raccourci, lancement), touches du champ (échap, flèches,
// entrée) prioritaires sur les raccourcis de la fenêtre, fermeture quand le focus part.

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/MultiCursor.h"
#include "project/ProjectIndex.h"
#include "ui/CommandPalette.h"
#include "ui/FileFinder.h"
#include "ui/FuzzyItemDelegate.h"

#include <QAction>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QListView>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

namespace {

void touch(const QDir &dir, const QString &name, const QByteArray &bytes = "x\n")
{
    QVERIFY(dir.mkpath(QFileInfo(dir.filePath(name)).path()));
    QFile f(dir.filePath(name));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

QStringList rows(const FuzzyPopup *popup)
{
    QStringList texts;
    for (int i = 0; i < popup->rowCount(); ++i)
        texts << popup->rowText(i);
    return texts;
}

QString rowData(const FuzzyPopup *popup, int row, int role)
{
    return popup->list()->model()->index(row, 0).data(role).toString();
}

} // namespace

class TestFuzzyFinder : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_config;

    QString configPath() const { return m_config.filePath(QStringLiteral("config.json")); }

    // Fenêtre visible et active, pour les tests de focus.
    static bool activate(MainWindow &window)
    {
        window.show();
        window.activateWindow();
        return QTest::qWaitForWindowActive(&window);
    }

private Q_SLOTS:
    void ctrlPOuvreUnFichierDuProjet()
    {
        QTemporaryDir project;
        const QDir dir(project.path());
        for (const char *name : {"src/editor/EditorTabs.cpp", "src/editor/Theme.cpp", "docs/editing.md",
                                 "build/EditorTabs.o", "README.md"})
            touch(dir, QString::fromLatin1(name));
        MainWindow window(configPath());
        window.openProject(project.path());
        // Paresseux : rien n'est parcouru avant le premier ctrl-p.
        QVERIFY(!window.projectIndex()->isReady());
        QVERIFY(!window.fileFinder());

        QVERIFY(window.commands()->run(QStringLiteral("fuzzy-finder:toggle-file-finder")));
        FileFinder *finder = window.fileFinder();
        QVERIFY(finder);
        QVERIFY(finder->isOpen());
        QTRY_VERIFY(window.projectIndex()->isReady());
        QTRY_COMPARE(finder->rowCount(), 4);   // build/ ignoré
        QVERIFY(finder->status().isEmpty());

        QTest::keyClicks(finder->field(), QStringLiteral("edtab"));
        QCOMPARE(rows(finder), QStringList{QStringLiteral("EditorTabs.cpp")});
        QCOMPARE(rowData(finder, 0, FuzzyItemDelegate::DetailRole), QStringLiteral("src/editor/EditorTabs.cpp"));
        // Lettres trouvées : surlignées dans le nom (E, d de Editor ; t, a, b de Tabs).
        const auto marks = finder->list()->model()->index(0, 0).data(FuzzyItemDelegate::TextMatchesRole).value<QList<int>>();
        QCOMPARE(marks.size(), 5);
        QCOMPARE(marks.first(), 0);

        QTest::keyClick(finder->field(), Qt::Key_Return);
        QVERIFY(!finder->isOpen());
        QCOMPARE(window.editorTabs()->count(), 1);
        QCOMPARE(window.editorTabs()->currentEditor()->filePath(),
                 QFileInfo(dir.filePath(QStringLiteral("src/editor/EditorTabs.cpp"))).canonicalFilePath());
    }

    void nomEtLigne()
    {
        QCOMPARE(FileFinder::splitLine(QStringLiteral("main.cpp:42")), std::make_pair(QStringLiteral("main.cpp"), 42));
        QCOMPARE(FileFinder::splitLine(QStringLiteral("main.cpp")), std::make_pair(QStringLiteral("main.cpp"), 0));
        QCOMPARE(FileFinder::splitLine(QStringLiteral(":7")), std::make_pair(QString(), 7));

        QTemporaryDir project;
        touch(QDir(project.path()), QStringLiteral("notes.txt"), "un\ndeux\ntrois\nquatre\n");
        MainWindow window(configPath());
        window.openProject(project.path());
        window.commands()->run(QStringLiteral("fuzzy-finder:toggle-file-finder"));
        FileFinder *finder = window.fileFinder();
        QTRY_COMPARE(finder->rowCount(), 1);
        QTest::keyClicks(finder->field(), QStringLiteral("notes:3"));
        QCOMPARE(finder->rowCount(), 1);
        finder->acceptCurrent();
        EditorTab *e = window.editorTabs()->currentEditor();
        QVERIFY(e);
        int line = -1;
        int index = -1;
        e->getCursorPosition(&line, &index);
        QCOMPARE(line, 2);
        // Ligne au-delà de la fin : dernière ligne.
        window.commands()->run(QStringLiteral("fuzzy-finder:toggle-file-finder"));
        QTest::keyClicks(finder->field(), QStringLiteral("notes:999"));
        finder->acceptCurrent();
        e->getCursorPosition(&line, &index);
        QCOMPARE(line, e->lines() - 1);
    }

    void ongletsRecentsEnTete()
    {
        QTemporaryDir project;
        const QDir dir(project.path());
        for (const char *name : {"a.txt", "b.txt", "c.txt", "d.txt"})
            touch(dir, QString::fromLatin1(name));
        MainWindow window(configPath());
        window.openProject(project.path());
        EditorTabs *tabs = window.editorTabs();
        tabs->openFile(dir.filePath(QStringLiteral("a.txt")));
        tabs->openFile(dir.filePath(QStringLiteral("c.txt")));
        tabs->openFile(dir.filePath(QStringLiteral("b.txt")));   // courant ; c utilisé juste avant

        // ctrl-b : onglets seulement, le précédent en tête, le courant à la fin.
        window.commands()->run(QStringLiteral("fuzzy-finder:toggle-buffer-finder"));
        FileFinder *finder = window.fileFinder();
        QCOMPARE(finder->source(), FileFinder::Source::OpenFiles);
        QCOMPARE(rows(finder), (QStringList{QStringLiteral("c.txt"), QStringLiteral("a.txt"), QStringLiteral("b.txt")}));
        finder->acceptCurrent();
        QCOMPARE(tabs->currentEditor()->displayName(), QStringLiteral("c.txt"));

        // ctrl-p, motif vide : onglets récents d'abord, puis le reste du projet, sans doublon.
        window.commands()->run(QStringLiteral("fuzzy-finder:toggle-file-finder"));
        QCOMPARE(finder->source(), FileFinder::Source::Project);
        QTRY_COMPARE(finder->rowCount(), 4);
        QCOMPARE(rows(finder), (QStringList{QStringLiteral("b.txt"), QStringLiteral("a.txt"), QStringLiteral("c.txt"),
                                            QStringLiteral("d.txt")}));
        // Même commande : ferme ; l'autre source : bascule sans fermer.
        window.commands()->run(QStringLiteral("fuzzy-finder:toggle-buffer-finder"));
        QVERIFY(finder->isOpen());
        QCOMPARE(finder->source(), FileFinder::Source::OpenFiles);
        window.commands()->run(QStringLiteral("fuzzy-finder:toggle-buffer-finder"));
        QVERIFY(!finder->isOpen());
    }

    void sansProjetDossierDuFichier()
    {
        QTemporaryDir dir;
        touch(QDir(dir.path()), QStringLiteral("here.txt"));
        touch(QDir(dir.path()), QStringLiteral("there.txt"));
        MainWindow window(configPath());
        window.openFile(QDir(dir.path()).filePath(QStringLiteral("here.txt")));
        window.commands()->run(QStringLiteral("fuzzy-finder:toggle-file-finder"));
        QCOMPARE(window.projectIndex()->root(), QFileInfo(QDir(dir.path()).filePath(QStringLiteral("here.txt"))).absolutePath());
        QTRY_COMPARE(window.fileFinder()->rowCount(), 2);

        // Ni projet ni fichier : onglets seulement, message sous la liste.
        MainWindow empty(configPath());
        empty.commands()->run(QStringLiteral("fuzzy-finder:toggle-file-finder"));
        QVERIFY(!empty.fileFinder()->status().isEmpty());
        QCOMPARE(empty.fileFinder()->rowCount(), 0);
    }

    void paletteDeCommandes()
    {
        MainWindow window(configPath());
        QVERIFY(!window.commandPalette());
        CommandRegistry *registry = window.commands();
        QVERIFY(registry->run(QStringLiteral("command-palette:toggle")));
        CommandPalette *palette = window.commandPalette();
        QVERIFY(palette && palette->isOpen());
        // Toutes les commandes sauf la palette elle-même, par ordre alphabétique des titres.
        // Commandes grisées (propres au cahier) masquées.
        const QStringList ids = registry->ids();
        const auto available = std::count_if(ids.cbegin(), ids.cend(),
                                             [&](const QString &id) { return registry->action(id)->isEnabled(); });
        QCOMPARE(palette->rowCount(), std::min<int>(FuzzyPopup::MaxRows, available - 1));
        QVERIFY(!rows(palette).contains(QStringLiteral("Palette de commandes")));
        QVERIFY(QString::localeAwareCompare(palette->rowText(0), palette->rowText(1)) <= 0);

        QTest::keyClicks(palette->field(), QStringLiteral("nouveau fich"));
        QCOMPARE(palette->rowText(0), QStringLiteral("Nouveau fichier"));
        QCOMPARE(rowData(palette, 0, FuzzyItemDelegate::DetailRole), QStringLiteral("application:new-file"));
        QCOMPARE(rowData(palette, 0, FuzzyItemDelegate::ShortcutRole),
                 QKeySequence(QStringLiteral("Ctrl+N")).toString(QKeySequence::NativeText));
        const int before = window.editorTabs()->count();
        QTest::keyClick(palette->field(), Qt::Key_Return);
        QVERIFY(!palette->isOpen());
        QCOMPARE(window.editorTabs()->count(), before + 1);

        // Recherche aussi dans l'identifiant.
        registry->run(QStringLiteral("command-palette:toggle"));
        QTest::keyClicks(palette->field(), QStringLiteral("tree-view:tog"));
        QCOMPARE(rowData(palette, 0, FuzzyItemDelegate::DetailRole), QStringLiteral("tree-view:toggle"));
        // Titres nettoyés.
        QCOMPARE(CommandPalette::cleanTitle(QStringLiteral("&Ouvrir un fichier…")), QStringLiteral("Ouvrir un fichier"));
        QCOMPARE(CommandPalette::cleanTitle(QStringLiteral("A && B...")), QStringLiteral("A & B"));
    }

    // Fenêtre flottante : coins et ombre laissent voir l'éditeur, toutes les lignes de même hauteur.
    void apparence()
    {
        MainWindow window(configPath());
        window.resize(1000, 700);
        window.show();
        window.commands()->run(QStringLiteral("command-palette:toggle"));
        CommandPalette *palette = window.commandPalette();
        QVERIFY(palette->isOpen());
        QImage image(palette->size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        palette->render(&image, {}, {}, QWidget::DrawChildren);
        QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(image.pixelColor(palette->field()->geometry().center()).alpha(), 255);
        const QListView *list = palette->list();
        QCOMPARE(list->sizeHintForRow(0), list->sizeHintForRow(5));
        QCOMPARE(list->height(), FuzzyPopup::VisibleRows * list->sizeHintForRow(0));
    }

    void touchesDuChampEtFocus()
    {
        MainWindow window(configPath());
        EditorTab *editor = window.editorTabs()->newFile();
        editor->setText(QStringLiteral("abc\ndef"));
        editor->setCursorPosition(0, 0);
        if (!activate(window))
            QSKIP("fenêtre non activable sur cette plateforme");
        editor->setFocus();
        QTRY_VERIFY(editor->hasFocus());

        CommandRegistry *registry = window.commands();
        registry->run(QStringLiteral("command-palette:toggle"));
        CommandPalette *palette = window.commandPalette();
        QTRY_VERIFY(palette->field()->hasFocus());
        // Placée en haut de la fenêtre, centrée, au-dessus des éditeurs.
        QVERIFY(palette->geometry().center().x() - window.width() / 2 <= 1);
        QVERIFY(palette->y() < window.height() / 3);

        // Flèches : la sélection bouge et boucle ; aucune commande de l'éditeur ne part.
        QTest::keyClick(palette->field(), Qt::Key_Down);
        QCOMPARE(palette->list()->currentIndex().row(), 1);
        QTest::keyClick(palette->field(), Qt::Key_Up);
        QTest::keyClick(palette->field(), Qt::Key_Up);
        QCOMPARE(palette->list()->currentIndex().row(), palette->rowCount() - 1);

        // Échap : pour la popup (et pas editor:consolidate-selections), focus rendu à l'éditeur.
        QTest::keyClick(palette->field(), Qt::Key_Escape);
        QVERIFY(!palette->isOpen());
        QTRY_VERIFY(editor->hasFocus());

        // ctrl-p puis ctrl-shift-p : une seule popup ouverte, le focus revient bien à l'éditeur.
        registry->run(QStringLiteral("fuzzy-finder:toggle-file-finder"));
        registry->run(QStringLiteral("command-palette:toggle"));
        QVERIFY(!window.fileFinder()->isOpen());
        QVERIFY(palette->isOpen());
        palette->dismiss();
        QTRY_VERIFY(editor->hasFocus());

        // Focus parti ailleurs (clic dans l'éditeur) : la popup se ferme.
        registry->run(QStringLiteral("command-palette:toggle"));
        QTRY_VERIFY(palette->field()->hasFocus());
        editor->setFocus();
        QTRY_VERIFY(!palette->isOpen());

        // Entrée dans le champ : la commande choisie part, une seule fois.
        registry->run(QStringLiteral("command-palette:toggle"));
        QTest::keyClicks(palette->field(), QStringLiteral("selectionner la ligne"));
        QCOMPARE(palette->rowText(0), QStringLiteral("Sélectionner la ligne"));
        QTest::keyClick(palette->field(), Qt::Key_Return);
        QTRY_VERIFY(editor->hasFocus());
        const QList<MultiCursor::Range> selected = MultiCursor::ranges(editor);
        QCOMPARE(selected.size(), 1);
        QCOMPARE(selected.first(), (MultiCursor::Range{0, 4}));   // la ligne et sa fin de ligne
    }
};

QTEST_MAIN(TestFuzzyFinder)
#include "tst_fuzzyfinder.moc"
