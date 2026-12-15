// Tests de SearchResultsView : remplissage par fichier, ligne raccourcie, aperçu des
// remplacements (littéral, regex, saut de ligne), bouton « Tout remplacer », clic.

#include "project/SearchHits.h"
#include "ui/PanelButton.h"
#include "ui/SearchResultDelegate.h"
#include "ui/SearchResultsView.h"

#include <QElapsedTimer>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <QTreeWidget>

namespace {

SearchHit hit(int line, const QString &text, qsizetype column, qsizetype length, QStringList captures = {})
{
    SearchHit h;
    h.line = line;
    h.lineText = text;
    h.column = column;
    h.length = length;
    h.captures = captures.isEmpty() ? QStringList{text.mid(column, length)} : captures;
    return h;
}

QPushButton *replaceButton(SearchResultsView &view)
{
    for (QPushButton *b : view.findChildren<QPushButton *>())
        if (b->text() == QStringLiteral("Tout remplacer"))
            return b;
    return nullptr;
}

} // namespace

class TestSearchResults : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void remplissage()
    {
        SearchResultsView view;
        view.begin(QStringLiteral("« foo » dans src"));
        view.addFile({QStringLiteral("/p/a.cpp"), QStringLiteral("a.cpp"),
                      {hit(0, QStringLiteral("    int foo;"), 8, 3), hit(4, QStringLiteral("foo()"), 0, 3)}});
        view.addFile({QStringLiteral("/p/b/c.h"), QStringLiteral("b/c.h"), {hit(9, QStringLiteral("x foo"), 2, 3)}});
        view.setSummary(QStringLiteral("3 occurrences dans 2 fichiers"));
        QCOMPARE(view.title(), QStringLiteral("« foo » dans src"));
        QCOMPARE(view.summary(), QStringLiteral("3 occurrences dans 2 fichiers"));
        QCOMPARE(view.hitCount(), 3);
        QCOMPARE(view.tree()->topLevelItemCount(), 2);
        QCOMPARE(view.tree()->topLevelItem(0)->text(0), QStringLiteral("a.cpp (2)"));
        QCOMPARE(view.tree()->topLevelItem(0)->data(0, SearchResultDelegate::CountRole).toInt(), 2);
        QVERIFY(view.tree()->topLevelItem(0)->isExpanded());
        QCOMPARE(view.displayedText(0, 0), QStringLiteral("int [foo];"));   // indentation retirée
        QCOMPARE(view.displayedText(1, 0), QStringLiteral("x [foo]"));
        // Nouvelle recherche : page vidée.
        view.begin(QStringLiteral("autre"));
        QCOMPARE(view.hitCount(), 0);
        QCOMPARE(view.tree()->topLevelItemCount(), 0);
        QVERIFY(view.summary().isEmpty());
    }

    void longueLigneRaccourcie()
    {
        SearchResultsView view;
        const QString line = QString(100, QLatin1Char('a')) + QStringLiteral("XY") + QString(300, QLatin1Char('b'));
        view.setFiles({{QStringLiteral("/f"), QStringLiteral("f"), {hit(0, line, 100, 2)}}});
        const QString shown = view.displayedText(0, 0);
        QVERIFY(shown.startsWith(QChar(0x2026) + QString(SearchResultsView::ContextBefore, QLatin1Char('a')) + QStringLiteral("[XY]")));
        QVERIFY(shown.endsWith(QString(10, QLatin1Char('b')) + QChar(0x2026)));
        QCOMPARE(shown.size(), 1 + SearchResultsView::ContextBefore + 4 + SearchResultsView::ContextAfter + 1);
    }

    void apercuDesRemplacements()
    {
        SearchResultsView view;
        view.setFiles({{QStringLiteral("/f"), QStringLiteral("f"),
                        {hit(0, QStringLiteral("nom=Ada;"), 0, 7,
                             {QStringLiteral("nom=Ada"), QStringLiteral("nom"), QStringLiteral("Ada")})}}});
        QPushButton *button = replaceButton(view);
        QVERIFY(button);
        QVERIFY(button->isHidden());
        QVERIFY(!view.previewEnabled());
        QCOMPARE(view.displayedText(0, 0), QStringLiteral("[nom=Ada];"));

        view.setReplacement(QStringLiteral("$2:$1"), false, true);   // littéral : tel quel
        QVERIFY(!button->isHidden());
        QCOMPARE(view.displayedText(0, 0), QStringLiteral("[nom=Ada→$2:$1];"));
        view.setReplacement(QStringLiteral("$2:$1"), true, true);
        QCOMPARE(view.displayedText(0, 0), QStringLiteral("[nom=Ada→Ada:nom];"));
        QCOMPARE(view.replacementFor(view.files().first().hits.first()), QStringLiteral("Ada:nom"));
        view.setReplacement(QStringLiteral("a\\nb"), true, true);   // saut de ligne montré par ↵
        QCOMPARE(view.displayedText(0, 0), QStringLiteral("[nom=Ada→a↵b];"));
        // Nouveaux fichiers : l'aperçu en cours s'applique aussi.
        view.setFiles({{QStringLiteral("/g"), QStringLiteral("g"), {hit(0, QStringLiteral("x=y"), 0, 3)}}});
        QCOMPARE(view.displayedText(0, 0), QStringLiteral("[x=y→a↵b]"));
        view.setReplacement(QString(), true, false);
        QVERIFY(button->isHidden());
        QCOMPARE(view.displayedText(0, 0), QStringLiteral("[x=y]"));
    }

    // Régression : chaque frappe dans « Remplacer » remesurait toutes les lignes (près
    // d'une minute par lettre avec 10000 occurrences : interface figée).
    void apercuRapideAvecBeaucoupDeLignes()
    {
        SearchResultsView view;
        QList<FileHits> files;
        for (int f = 0; f < 100; ++f) {
            FileHits file{QStringLiteral("/p/%1").arg(f), QStringLiteral("%1").arg(f), {}};
            for (int h = 0; h < 100; ++h)
                file.hits << hit(h, QStringLiteral("    const int x = %1;").arg(h), 4, 5);
            files << file;
        }
        view.resize(600, 400);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QElapsedTimer timer;
        timer.start();
        view.setFiles(files);
        QCoreApplication::processEvents();
        for (const QString &r : {QStringLiteral("c"), QStringLiteral("co"), QStringLiteral("con")}) {
            view.setReplacement(r, false, true);
            QCoreApplication::processEvents();
        }
        QVERIFY2(timer.elapsed() < 3000, qPrintable(QStringLiteral("%1 ms").arg(timer.elapsed())));
        QCOMPARE(view.displayedText(99, 99), QStringLiteral("[const→con] int x = 99;"));
    }

    void clicEtBoutons()
    {
        SearchResultsView view;
        view.setFiles({{QStringLiteral("/f"), QStringLiteral("f"),
                        {hit(0, QStringLiteral("foo"), 0, 3), hit(1, QStringLiteral("foo"), 0, 3)}}});
        view.setReplacement(QStringLiteral("x"), false, true);
        view.resize(500, 300);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QSignalSpy activated(&view, &SearchResultsView::hitActivated);
        QSignalSpy replaceAll(&view, &SearchResultsView::replaceAllRequested);
        QSignalSpy closed(&view, &SearchResultsView::closeRequested);

        QTreeWidgetItem *second = view.tree()->topLevelItem(0)->child(1);
        QTest::mouseClick(view.tree()->viewport(), Qt::LeftButton, {},
                          view.tree()->visualItemRect(second).center());
        QCOMPARE(activated.size(), 1);
        QCOMPARE(activated.at(0).at(0).toInt(), 0);
        QCOMPARE(activated.at(0).at(1).toInt(), 1);
        // Clic sur la ligne du fichier : rien.
        QTest::mouseClick(view.tree()->viewport(), Qt::LeftButton, {},
                          view.tree()->visualItemRect(view.tree()->topLevelItem(0)).center());
        QCOMPARE(activated.size(), 1);

        QTest::mouseClick(replaceButton(view), Qt::LeftButton);
        QCOMPARE(replaceAll.size(), 1);
        for (PanelButton *b : view.findChildren<PanelButton *>())
            if (b->glyph() == PanelButton::Glyph::Close)
                QTest::mouseClick(b, Qt::LeftButton);
        QCOMPARE(closed.size(), 1);
    }
};

QTEST_MAIN(TestSearchResults)
#include "tst_searchresults.moc"
