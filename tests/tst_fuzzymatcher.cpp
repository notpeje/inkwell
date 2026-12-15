// Tests du score flou (FuzzyMatcher) : sous-suite sans casse, positions retenues, bonus
// de début de mot et de lettres consécutives, préférence pour le nom du fichier en mode
// chemin, espaces du motif ignorés, textes démesurés.

#include "ui/FuzzyMatcher.h"

#include <QElapsedTimer>
#include <QTest>

class TestFuzzyMatcher : public QObject
{
    Q_OBJECT

private:
    // Le texte a qui gagne contre b pour ce motif.
    static bool beats(const QString &query, const QString &a, const QString &b,
                      FuzzyMatcher::Mode mode = FuzzyMatcher::Mode::Text)
    {
        const FuzzyMatcher m(query, mode);
        return m.score(a).value_or(-1e9) > m.score(b).value_or(-1e9);
    }

private Q_SLOTS:
    void sousSuiteSansCasse()
    {
        const FuzzyMatcher m(QStringLiteral("MWn"));
        QVERIFY(m.matches(QStringLiteral("MainWindow")));
        QVERIFY(m.score(QStringLiteral("mainwindow")).has_value());
        QVERIFY(!m.score(QStringLiteral("window main")).has_value());   // ordre imposé
        QVERIFY(!m.matches(QStringLiteral("MW")));
        // Sans accents : « selection » trouve « Sélection », et l'inverse.
        QVERIFY(FuzzyMatcher(QStringLiteral("selection")).matches(QStringLiteral("Sélection")));
        QVERIFY(FuzzyMatcher(QStringLiteral("élément")).matches(QStringLiteral("ELEMENT")));
        // Motif vide : tout correspond, à score nul, sans surlignage.
        const FuzzyMatcher empty;
        QVERIFY(empty.isEmpty());
        QCOMPARE(empty.score(QStringLiteral("abc")).value_or(-1), 0.0);
        QVERIFY(empty.positions(QStringLiteral("abc")).isEmpty());
    }

    void positionsDuMeilleurPlacement()
    {
        // « ab » : le a isolé du début est sauté au profit de « ab » consécutifs.
        const FuzzyMatcher m(QStringLiteral("ab"));
        QCOMPARE(m.positions(QStringLiteral("a_xab")), (QList<int>{3, 4}));
        // Débuts de mots préférés : « fb » → f de foo, b de bar.
        const FuzzyMatcher fb(QStringLiteral("fb"));
        QCOMPARE(fb.positions(QStringLiteral("xfoo_bar")), (QList<int>{1, 5}));
        QVERIFY(m.positions(QStringLiteral("xyz")).isEmpty());
    }

    void bonusEtPenalites()
    {
        // Consécutif > dispersé.
        QVERIFY(beats(QStringLiteral("main"), QStringLiteral("main.cpp"), QStringLiteral("m_a_i_n.cpp")));
        // Début de mot (CamelCase, après « _ ») > milieu de mot.
        QVERIFY(beats(QStringLiteral("mw"), QStringLiteral("MainWindow"), QStringLiteral("mower")));
        QVERIFY(beats(QStringLiteral("fs"), QStringLiteral("file_search"), QStringLiteral("fusses")));
        // À placement égal, le texte le plus court (moins de caractères sautés).
        QVERIFY(beats(QStringLiteral("ab"), QStringLiteral("ab"), QStringLiteral("abcdef")));
        // Texte identique au motif : meilleur que tout le reste.
        QVERIFY(beats(QStringLiteral("tab"), QStringLiteral("tab"), QStringLiteral("table")));
    }

    void modeChemin()
    {
        const auto path = FuzzyMatcher::Mode::Path;
        // Tout dans le nom du fichier : bonus.
        QVERIFY(beats(QStringLiteral("main"), QStringLiteral("src/deep/main.cpp"),
                      QStringLiteral("main/other/x.cpp"), path));
        QVERIFY(beats(QStringLiteral("edtab"), QStringLiteral("src/editor/EditorTabs.cpp"),
                      QStringLiteral("src/editor/Theme.cpp"), path));
        // Positions prises dans le nom quand c'est lui qui gagne.
        const FuzzyMatcher m(QStringLiteral("main"), path);
        QCOMPARE(m.positions(QStringLiteral("main/src/main.cpp")), (QList<int>{9, 10, 11, 12}));
        // Motif à cheval sur dossier et nom : chemin entier.
        const FuzzyMatcher across(QStringLiteral("srcmain"), path);
        QVERIFY(across.score(QStringLiteral("src/main.cpp")).has_value());
        QCOMPARE(across.positions(QStringLiteral("src/main.cpp")).size(), 7);
    }

    void espacesIgnoresEtTexteDemesure()
    {
        const FuzzyMatcher m(QStringLiteral("main cpp"), FuzzyMatcher::Mode::Path);
        QVERIFY(m.matches(QStringLiteral("src/main.cpp")));
        QCOMPARE(m.query(), QStringLiteral("maincpp"));

        // Au-delà de MaxLength : correspondance au score minimal, sans calcul quadratique.
        const QString huge = QString(5000, QLatin1Char('x')) + QStringLiteral("abc");
        const FuzzyMatcher abc(QStringLiteral("abc"));
        QVERIFY(abc.score(huge).has_value());
        QCOMPARE(abc.positions(huge), (QList<int>{5000, 5001, 5002}));
        QVERIFY(beats(QStringLiteral("abc"), QStringLiteral("xxabc"), huge));
    }

    void vitesseSurBeaucoupDeChemins()
    {
        // 50000 chemins plausibles : le tri d'une frappe doit rester bien sous la frappe.
        QStringList paths;
        for (int i = 0; i < 50000; ++i)
            paths << QStringLiteral("src/module%1/sub%2/file_%3_name.cpp").arg(i % 97).arg(i % 13).arg(i);
        const FuzzyMatcher m(QStringLiteral("mod5sub3fn"), FuzzyMatcher::Mode::Path);
        QElapsedTimer timer;
        timer.start();
        int found = 0;
        for (const QString &p : paths)
            found += m.score(p).has_value();
        QVERIFY(found > 0);
        QVERIFY2(timer.elapsed() < 1500, qPrintable(QString::number(timer.elapsed())));
    }
};

QTEST_GUILESS_MAIN(TestFuzzyMatcher)
#include "tst_fuzzymatcher.moc"
