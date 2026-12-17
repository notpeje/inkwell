// Fiches : réécriture d'une propriété de l'en-tête sans toucher au reste, et tableau.

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "notebook/FrontMatter.h"
#include "notebook/NotebookSpace.h"
#include "notebook/NoteIndex.h"
#include "notebook/NoteTableFilter.h"
#include "notebook/NoteTableView.h"
#include "ui/MarkdownView.h"

#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTableView>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class TestNoteTable : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;
    QString m_root, m_dir;

    void write(const QString &name, const QByteArray &data)
    {
        const QString path = m_dir + QLatin1Char('/') + name;
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    QByteArray read(const QString &name) const
    {
        QFile f(m_dir + QLatin1Char('/') + name);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<absent>");
    }
    std::unique_ptr<MainWindow> open()
    {
        auto w = std::make_unique<MainWindow>(m_root + QStringLiteral("/config.json"));
        w->show();
        w->commands()->run(QStringLiteral("notebook:toggle"));
        return w;
    }
    static NoteTableView *table(MainWindow &w)
    {
        w.commands()->run(QStringLiteral("notebook:table"));
        return w.notebook()->table();
    }
    static QStringList columns(const NoteTableView *t)
    {
        QStringList names;
        const QHeaderView *h = t->table()->horizontalHeader();
        for (int v = 0; v < h->count(); ++v)
            if (!h->isSectionHidden(h->logicalIndex(v)))
                names << t->table()->model()->headerData(h->logicalIndex(v), Qt::Horizontal).toString();
        return names;
    }
    static int column(const NoteTableView *t, const char *name)
    {
        const QAbstractItemModel *m = t->table()->model();
        for (int c = 0; c < m->columnCount(); ++c)
            if (m->headerData(c, Qt::Horizontal).toString() == QString::fromUtf8(name))
                return c;
        return -1;
    }
    static QStringList names(const NoteTableView *t)
    {
        QStringList list;
        for (int r = 0; r < t->table()->model()->rowCount(); ++r)
            list << t->table()->model()->index(r, 0).data().toString();
        return list;
    }
    static QModelIndex cell(const NoteTableView *t, const char *name, const char *col)
    {
        return t->table()->model()->index(int(names(t).indexOf(QString::fromUtf8(name))), column(t, col));
    }
    void contacts()
    {
        write(QStringLiteral("Contacts/Paul.md"), "---\ntype: contact\ntéléphone: \"06 01\"\nville: Lyon\ntags: [ami, vélo]\n---\n\n# Paul\n");
        write(QStringLiteral("Contacts/Léa.md"), "---\ntype: Contact\nville: Écully\nâge: 9\nmétier: |\n  ligne 1\n  ligne 2\n---\n# Léa\n");
        write(QStringLiteral("Contacts/Zoé.md"), "---\r\ntype: contact\r\nâge: 10\r\ntags:\r\n  - ami\r\n---\r\n# Zoé\r\n");
        write(QStringLiteral("Toit.md"), "---\ntype: projet\nstatut: en cours\n---\n");
        write(QStringLiteral("libre.md"), "# rien\n");
    }

private Q_SLOTS:
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        m_root = QFileInfo(m_tmp->path()).canonicalFilePath();
        m_dir = m_root + QStringLiteral("/cahier");
        QVERIFY(QDir().mkpath(m_dir));
        QFile config(m_root + QStringLiteral("/config.json"));
        QVERIFY(config.open(QIODevice::WriteOnly));
        config.write("{\"notebook\": {\"path\": \"" + m_dir.toUtf8() + "\"}}");
    }

    void enTete_data()
    {
        QTest::addColumn<QString>("before");
        QTest::addColumn<QString>("key");
        QTest::addColumn<QString>("value");
        QTest::addColumn<QString>("after");   // « REFUS »
        const auto row = [](const char *name, const char *before, const char *key, const char *value, const char *after) {
            QTest::newRow(name) << QString::fromUtf8(before) << QString::fromUtf8(key) << QString::fromUtf8(value) << QString::fromUtf8(after);
        };
        row("simple", "---\na: 1\nville: Lyon\nb: 2\n---\nville: corps\n", "ville", "Paris", "---\na: 1\nville: Paris\nb: 2\n---\nville: corps\n");
        row("vide", "---\nville:\n---\n", "ville", "Aix", "---\nville: Aix\n---\n");
        row("effacer", "---\nville: Lyon\n---\nx", "ville", "", "---\nville:\n---\nx");
        row("ajout", "---\na: 1\n---\nx", "ville", "Aix", "---\na: 1\nville: Aix\n---\nx");
        row("sans en-tête", "# Titre\n", "ville", "Aix", "---\nville: Aix\n---\n\n# Titre\n");
        row("crlf", "---\r\nville: Lyon\r\n---\r\nx\r\n", "ville", "Aix", "---\r\nville: Aix\r\n---\r\nx\r\n");
        row("guillemets gardés", "---\nt: \"06 01\"\n---\n", "t", "06 02", "---\nt: \"06 02\"\n---\n");
        row("zéro devant", "---\nt:\n---\n", "t", "0601020304", "---\nt: \"0601020304\"\n---\n");
        row("plus devant", "---\nt: 1\n---\n", "t", "+33 6", "---\nt: \"+33 6\"\n---\n");
        row("deux points", "---\nn: a\n---\n", "n", "dit : \"oui\" \\o/", "---\nn: \"dit : \\\"oui\\\" \\\\o/\"\n---\n");
        row("lien", "---\np: \"[[Toit]]\"\n---\n", "p", "[[Mur]]", "---\np: \"[[Mur]]\"\n---\n");
        row("url", "---\nu: https://a.b/c\n---\n", "u", "https://d.e/#f", "---\nu: https://d.e/#f\n---\n");
        row("liste", "---\nx: [a, b]\n---\n", "x", "a, c ,a", "---\nx: [a, c]\n---\n");
        row("liste dessous", "---\nx:\n  - a\n  - b\ny: 1\n---\n", "x", "c, d: e", "---\nx:\n  - c\n  - \"d: e\"\ny: 1\n---\n");
        row("tags vides", "---\ntags:\n---\n", "tags", "ami, lyon", "---\ntags: [ami, lyon]\n---\n");
        row("casse du nom", "---\nVille: Lyon\n---\n", "ville", "Aix", "---\nVille: Aix\n---\n");
        row("retour à la ligne", "---\nn: a\n---\n", "n", "x\n---\ntype: pirate", "---\nn: \"x --- type: pirate\"\n---\n");
        row("plusieurs lignes", "---\nn: |\n  a\n  b\n---\n", "n", "c", "REFUS");
        row("objet", "---\nn:\n  a: 1\n---\n", "n", "c", "REFUS");
        row("commentaire", "---\nn: a # note\n---\n", "n", "c", "REFUS");
        row("virgule citée", "---\nn: [\"a, b\", c]\n---\n", "n", "c", "REFUS");
        row("jamais fermé", "---\nn: a\ntexte\n", "n", "c", "REFUS");
        row("voisin compliqué", "---\nn: a\nm: |\n  # x\n  b: 2\n---\n", "n", "c", "---\nn: c\nm: |\n  # x\n  b: 2\n---\n");
    }
    void enTete()
    {
        QFETCH(QString, before);
        QFETCH(QString, key);
        QFETCH(QString, value);
        QFETCH(QString, after);
        QCOMPARE(FrontMatter::set(before, key, value).value_or(QStringLiteral("REFUS")), after);
    }

    void contenu()
    {
        contacts();
        auto w = open();
        w->notebook()->tabs()->openFile(m_dir + QStringLiteral("/Toit.md"));
        NoteTableView *t = table(*w);
        QCOMPARE(t->type(), QStringLiteral("projet"));          // celui de la note courante
        QCOMPARE(t->types()->count(), 2);                       // modèles exclus, « Contact » = « contact »
        t->refresh(QStringLiteral("contact"));
        QCOMPARE(names(t), (QStringList{QStringLiteral("Léa"), QStringLiteral("Paul"), QStringLiteral("Zoé")}));
        const QStringList shown = columns(t);
        QCOMPARE(shown.mid(0, 2), (QStringList{QStringLiteral("Nom"), QStringLiteral("Téléphone")}));   // ordre du modèle
        QCOMPARE(shown.mid(shown.size() - 2), (QStringList{QStringLiteral("Âge"), QStringLiteral("Métier")}));
        QVERIFY(!shown.contains(QStringLiteral("Type")) && !shown.contains(QStringLiteral("Dossier")));
        QCOMPARE(cell(t, "Paul", "Tags").data().toString(), QStringLiteral("ami, vélo"));
        // Tri numérique, cases vides à la fin dans les deux sens.
        t->table()->sortByColumn(column(t, "Âge"), Qt::AscendingOrder);
        QCOMPARE(names(t), (QStringList{QStringLiteral("Léa"), QStringLiteral("Zoé"), QStringLiteral("Paul")}));
        t->table()->sortByColumn(column(t, "Âge"), Qt::DescendingOrder);
        QCOMPARE(names(t), (QStringList{QStringLiteral("Zoé"), QStringLiteral("Léa"), QStringLiteral("Paul")}));
        t->filter()->setText(QStringLiteral("ecul lea"));
        QCOMPARE(names(t), QStringList{QStringLiteral("Léa")});
        t->filter()->clear();
        QCOMPARE(names(t).size(), 3);
    }

    void modifierUneCase()
    {
        contacts();
        auto w = open();
        EditorTab *paul = w->notebook()->tabs()->openFile(m_dir + QStringLiteral("/Contacts/Paul.md"));
        NoteTableView *t = table(*w);
        QAbstractItemModel *m = t->table()->model();
        // Note fermée.
        QVERIFY(m->setData(cell(t, "Zoé", "Ville"), QStringLiteral("Aix")));
        QCOMPARE(read(QStringLiteral("Contacts/Zoé.md")), QByteArray("---\r\ntype: contact\r\nâge: 10\r\ntags:\r\n  - ami\r\nville: Aix\r\n---\r\n# Zoé\r\n"));
        QCOMPARE(cell(t, "Zoé", "Ville").data().toString(), QStringLiteral("Aix"));
        // Note ouverte : annulable dans son onglet, et déjà sur le disque.
        const QString before = paul->text();
        QVERIFY(m->setData(cell(t, "Paul", "Ville"), QStringLiteral("Nice")));
        QVERIFY(paul->text().contains(QStringLiteral("ville: Nice")));
        QCOMPARE(QString::fromUtf8(read(QStringLiteral("Contacts/Paul.md"))), paul->text());
        // Trop compliqué : refusé, note intacte.
        const QByteArray lea = read(QStringLiteral("Contacts/Léa.md"));
        QVERIFY(!m->setData(cell(t, "Léa", "Métier"), QStringLiteral("x")));
        QCOMPARE(read(QStringLiteral("Contacts/Léa.md")), lea);
        // Au clavier : Entrée modifie, la note affichée derrière ne reçoit rien.
        t->table()->setCurrentIndex(cell(t, "Paul", "Téléphone"));
        QTest::keyClick(t->table(), Qt::Key_Return);
        auto *field = t->table()->viewport()->findChild<QLineEdit *>();
        QVERIFY(field);
        field->setText(QStringLiteral("07 02"));
        QTest::keyClick(field, Qt::Key_Return);
        QTRY_VERIFY(read(QStringLiteral("Contacts/Paul.md")).contains("téléphone: \"07 02\""));
        QVERIFY(w->commands()->run(QStringLiteral("editor:delete-line")));
        QVERIFY(w->commands()->run(QStringLiteral("core:undo")));
        QVERIFY(paul->text().contains(QStringLiteral("07 02")));
        QVERIFY(w->commands()->run(QStringLiteral("core:copy")));
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("07 02"));
        w->notebook()->closeTable();
        paul->undo();
        paul->undo();
        QCOMPARE(paul->text(), before);
    }

    void changementAilleurs()
    {
        contacts();
        auto w = open();
        w->notebook()->tabs()->openFile(m_dir + QStringLiteral("/Contacts/Paul.md"));
        NoteTableView *t = table(*w);
        t->table()->setCurrentIndex(cell(t, "Paul", "Ville"));
        t->table()->edit(t->table()->currentIndex());
        write(QStringLiteral("Contacts/Anna.md"), "---\ntype: contact\nville: Rome\n---\n");
        w->notebook()->noteIndex()->refresh();
        QTest::qWait(300);
        QVERIFY(t->table()->viewport()->findChild<QLineEdit *>());     // saisie pas interrompue
        QTest::keyClick(t->table()->viewport()->findChild<QLineEdit *>(), Qt::Key_Escape);
        QTRY_COMPARE(names(t).size(), 4);
        QCOMPARE(t->table()->currentIndex(), cell(t, "Paul", "Ville"));   // même case
    }

    void placeEtRetour()
    {
        contacts();
        auto w = open();
        w->notebook()->tabs()->openFile(m_dir + QStringLiteral("/libre.md"));
        NoteTableView *t = table(*w);
        QVERIFY(t->isVisible() && !w->notebook()->tabs()->isVisible());
        QVERIFY(!w->notebook()->markdownView()->isVisible());          // pas d'aperçu ici
        QVERIFY(!w->notebook()->textEditor());
        QVERIFY(w->commands()->run(QStringLiteral("find-and-replace:show")));
        QCOMPARE(w->focusWidget(), t->filter());
        QTest::keyClick(t->filter(), Qt::Key_Escape);
        QTest::keyClick(t->table(), Qt::Key_Escape);
        QVERIFY(!t->isVisible() && w->notebook()->markdownView()->isVisible());
        table(*w);
        QVERIFY(w->commands()->run(QStringLiteral("core:close")));     // ferme le tableau, pas la note
        QVERIFY(!t->isVisible());
        QCOMPARE(w->notebook()->tabs()->count(), 1);
        table(*w);
        t->refresh(QStringLiteral("contact"));
        t->table()->setCurrentIndex(cell(t, "Léa", "Nom"));
        QTest::keyClick(t->table(), Qt::Key_Return);
        QVERIFY(!t->isVisible());
        QVERIFY(w->notebook()->tabs()->currentEditor()->filePath().endsWith(QStringLiteral("/Léa.md")));
        table(*w);                                                     // note déjà devant : revient aussi
        w->notebook()->tabs()->openFile(m_dir + QStringLiteral("/Contacts/Léa.md"));
        QVERIFY(!t->isVisible());
    }

    void presentationGardee()
    {
        contacts();
        QStringList wanted;
        {
            auto w = open();
            w->notebook()->tabs()->openFile(m_dir + QStringLiteral("/Contacts/Paul.md"));
            NoteTableView *t = table(*w);
            QHeaderView *h = t->table()->horizontalHeader();
            h->moveSection(h->visualIndex(column(t, "Ville")), 1);
            h->resizeSection(column(t, "Ville"), 222);
            h->setSectionHidden(column(t, "Mail"), true);
            t->table()->sortByColumn(column(t, "Ville"), Qt::DescendingOrder);
            wanted = columns(t);
            QCOMPARE(wanted.at(1), QStringLiteral("Ville"));
            w->close();
        }
        auto w = open();
        NoteTableView *t = table(*w);
        QCOMPARE(t->type(), QStringLiteral("contact"));
        QCOMPARE(columns(t), wanted);
        QCOMPARE(t->table()->columnWidth(column(t, "Ville")), 222);
        QCOMPARE(t->table()->horizontalHeader()->sortIndicatorOrder(), Qt::DescendingOrder);
        // Une propriété nouvelle arrive au bout, sans déranger le reste.
        write(QStringLiteral("Contacts/Anna.md"), "---\ntype: contact\nsurnom: Nana\n---\n");
        w->notebook()->noteIndex()->updateFile(m_dir + QStringLiteral("/Contacts/Anna.md"));
        QVERIFY(columns(t).contains(QStringLiteral("Surnom")));
        QCOMPARE(columns(t).at(1), QStringLiteral("Ville"));
        QVERIFY(!columns(t).contains(QStringLiteral("Mail")));
    }

    void nouvelleFicheEtVide()
    {
        auto w = open();
        NoteTableView *t = table(*w);
        QVERIFY(t->isVisible());
        QCOMPARE(names(t).size(), 0);                                  // aucune fiche : pas de plantage
        w->notebook()->setNoteAsker([](const QStringList &) { return NotebookSpace::NewNote{QStringLiteral("Max"), QStringLiteral("Contact")}; });
        Q_EMIT t->newRequested(QStringLiteral("contact"));
        QVERIFY(!t->isVisible());                                      // la fiche s'ouvre
        QVERIFY(read(QStringLiteral("Contacts/Max.md")).contains("type: contact"));
        table(*w);
        QCOMPARE(names(t), QStringList{QStringLiteral("Max")});
    }

    // Langue « C » (serveur, intégration continue) : les nombres restent triés par valeur.
    void triSansLangue()
    {
        const QLocale before;
        QLocale::setDefault(QLocale::c());
        QStandardItemModel source;
        for (const char *v : {"10", "", "9", "v10", "v2", "007", "abc", "Abd", "8"})
            source.appendRow(new QStandardItem(QString::fromUtf8(v)));
        NoteTableFilter filter;
        filter.setSourceModel(&source);
        QLocale::setDefault(before);
        filter.sort(0, Qt::AscendingOrder);
        QStringList sorted;
        for (int r = 0; r < filter.rowCount(); ++r)
            sorted << filter.index(r, 0).data().toString();
        QCOMPARE(sorted, (QStringList{QStringLiteral("007"), QStringLiteral("8"), QStringLiteral("9"),
                                      QStringLiteral("10"), QStringLiteral("abc"), QStringLiteral("Abd"),
                                      QStringLiteral("v2"), QStringLiteral("v10"), QString()}));
    }

    void grandTableau()
    {
        for (int n = 0; n < 5000; ++n)
            write(QStringLiteral("Contacts/note %1.md").arg(n), "---\ntype: contact\nville: V" + QByteArray::number(n % 90) + "\ntéléphone: 0" + QByteArray::number(n) + "\n---\n");
        auto w = open();
        w->notebook()->noteIndex()->ensureReady();
        QElapsedTimer clock;
        clock.start();
        NoteTableView *t = table(*w);
        qInfo("ouverture : %lld ms", clock.restart());
        QCOMPARE(names(t).size(), 5000);
        clock.restart();
        t->filter()->setText(QStringLiteral("v42"));
        qInfo("filtre : %lld ms", clock.restart());
        t->filter()->clear();
        clock.restart();
        QVERIFY(t->table()->model()->setData(cell(t, "note 42", "Ville"), QStringLiteral("Aix")));
        qInfo("une case : %lld ms", clock.restart());
        t->table()->sortByColumn(column(t, "Ville"), Qt::AscendingOrder);
        qInfo("tri : %lld ms", clock.elapsed());
    }
};

QTEST_MAIN(TestNoteTable)
#include "tst_notetable.moc"
