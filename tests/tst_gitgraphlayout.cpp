// Tests de GitGraphLayout : historique linéaire, branche et fusion, deux racines,
// réutilisation d'une voie libérée, couleurs, et continuité des voies d'une ligne à la
// suivante sur un historique plus touffu (ce qui sort en bas d'une ligne entre en haut
// de la suivante).

#include "git/GitGraphLayout.h"

#include <QSet>
#include <QTest>

namespace {

using Segment = GitGraphLayout::Segment;

GitLog::Commit commit(const QString &oid, const QStringList &parents = {})
{
    GitLog::Commit c;
    c.oid = oid;
    c.parents = parents;
    return c;
}

QSet<int> bottomColumns(const GitGraphLayout::Row &row)
{
    QSet<int> columns;
    for (const Segment &s : row.segments) {
        if (s.kind == Segment::Out || s.kind == Segment::Through)
            columns << s.to;
    }
    return columns;
}

QSet<int> topColumns(const GitGraphLayout::Row &row)
{
    QSet<int> columns;
    for (const Segment &s : row.segments) {
        if (s.kind == Segment::In || s.kind == Segment::Through)
            columns << s.from;
    }
    return columns;
}

} // namespace

class TestGitGraphLayout : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void lineaire()
    {
        const auto rows = GitGraphLayout::compute(
            {commit(QStringLiteral("c"), {QStringLiteral("b")}), commit(QStringLiteral("b"), {QStringLiteral("a")}),
             commit(QStringLiteral("a"))});
        QCOMPARE(rows.size(), 3);
        for (const auto &row : rows) {
            QCOMPARE(row.column, 0);
            QCOMPARE(row.width, 1);
            QCOMPARE(row.color, rows.first().color);
        }
        QCOMPARE(rows.at(0).segments, (QList<Segment>{{Segment::Out, 0, 0, 0}}));
        QCOMPARE(rows.at(1).segments, (QList<Segment>{{Segment::In, 0, 0, 0}, {Segment::Out, 0, 0, 0}}));
        QCOMPARE(rows.at(2).segments, (QList<Segment>{{Segment::In, 0, 0, 0}}));
        QCOMPARE(GitGraphLayout::maxWidth(rows), 1);
    }

    void brancheEtFusion()
    {
        // m fusionne c (branche) dans b ; les deux partent de a.
        const auto rows = GitGraphLayout::compute(
            {commit(QStringLiteral("m"), {QStringLiteral("b"), QStringLiteral("c")}),
             commit(QStringLiteral("c"), {QStringLiteral("a")}), commit(QStringLiteral("b"), {QStringLiteral("a")}),
             commit(QStringLiteral("a"))});
        QCOMPARE(rows.at(0).column, 0);
        QCOMPARE(rows.at(0).width, 2);
        QCOMPARE(rows.at(0).segments, (QList<Segment>{{Segment::Out, 0, 0, 0}, {Segment::Out, 0, 1, 1}}));
        // c dans la voie ouverte par la fusion, b continue à gauche.
        QCOMPARE(rows.at(1).column, 1);
        QCOMPARE(rows.at(1).color, 1);
        QVERIFY(rows.at(1).segments.contains(Segment{Segment::Through, 0, 0, 0}));
        // b rejoint a, déjà attendu dans la voie 1.
        QCOMPARE(rows.at(2).column, 0);
        QVERIFY(rows.at(2).segments.contains(Segment{Segment::Out, 0, 1, 1}));
        QCOMPARE(rows.at(3).column, 1);
        QCOMPARE(GitGraphLayout::maxWidth(rows), 2);
    }

    void deuxEnfantsDuMemeParent()
    {
        // x et y (deux branches) partent de a : a reçoit deux voies.
        const auto rows = GitGraphLayout::compute(
            {commit(QStringLiteral("x"), {QStringLiteral("a")}), commit(QStringLiteral("y"), {QStringLiteral("a")}),
             commit(QStringLiteral("a"))});
        QCOMPARE(rows.at(0).column, 0);
        QCOMPARE(rows.at(1).column, 1);
        QVERIFY(rows.at(1).segments.contains(Segment{Segment::Out, 1, 0, 0}));
        QCOMPARE(rows.at(2).column, 0);
        QCOMPARE(rows.at(2).width, 1);
    }

    void deuxRacines()
    {
        const auto rows = GitGraphLayout::compute({commit(QStringLiteral("x")), commit(QStringLiteral("y"))});
        QCOMPARE(rows.at(0).column, 0);
        QCOMPARE(rows.at(1).column, 0);
        QVERIFY(rows.at(0).color != rows.at(1).color);
        QVERIFY(rows.at(1).segments.isEmpty());
    }

    void voieReutilisee()
    {
        // La branche c se termine (racine r) : sa voie sert à la tête suivante (d).
        const auto rows = GitGraphLayout::compute(
            {commit(QStringLiteral("b"), {QStringLiteral("a")}), commit(QStringLiteral("c"), {QStringLiteral("r")}),
             commit(QStringLiteral("r")), commit(QStringLiteral("d"), {QStringLiteral("a")}),
             commit(QStringLiteral("a"))});
        QCOMPARE(rows.at(1).column, 1);
        QCOMPARE(rows.at(2).column, 1);
        QCOMPARE(rows.at(3).column, 1);   // voie 1 libérée par r, reprise
        QCOMPARE(GitGraphLayout::maxWidth(rows), 2);
    }

    void continuiteDesVoies()
    {
        // Historique plus touffu : plusieurs fusions croisées, branches qui naissent et meurent.
        const QList<GitLog::Commit> commits = {
            commit(QStringLiteral("m2"), {QStringLiteral("m1"), QStringLiteral("f2")}),
            commit(QStringLiteral("f2"), {QStringLiteral("f1")}),
            commit(QStringLiteral("m1"), {QStringLiteral("d"), QStringLiteral("g1")}),
            commit(QStringLiteral("g1"), {QStringLiteral("b")}),
            commit(QStringLiteral("f1"), {QStringLiteral("c")}),
            commit(QStringLiteral("d"), {QStringLiteral("c")}),
            commit(QStringLiteral("c"), {QStringLiteral("b"), QStringLiteral("h")}),
            commit(QStringLiteral("h")),
            commit(QStringLiteral("b"), {QStringLiteral("a")}),
            commit(QStringLiteral("a")),
        };
        const auto rows = GitGraphLayout::compute(commits);
        QCOMPARE(rows.size(), commits.size());
        QVERIFY(topColumns(rows.first()).isEmpty());
        for (int i = 1; i < rows.size(); ++i)
            QCOMPARE(topColumns(rows.at(i)), bottomColumns(rows.at(i - 1)));
        QVERIFY(bottomColumns(rows.last()).isEmpty());
        for (const auto &row : rows) {
            QVERIFY(row.column < row.width);
            for (const Segment &s : row.segments)
                QVERIFY(s.from < row.width && s.to < row.width);
        }
    }

    void vide()
    {
        QVERIFY(GitGraphLayout::compute({}).isEmpty());
        QCOMPARE(GitGraphLayout::maxWidth({}), 0);
    }
};

QTEST_GUILESS_MAIN(TestGitGraphLayout)
#include "tst_gitgraphlayout.moc"
