#include "git/GitGraphLayout.h"

#include <algorithm>

namespace {

// Voie libre la plus à gauche ; ajoutée à droite s'il n'y en a pas.
int freeLane(QList<QString> &lanes, QList<int> &colors)
{
    for (int i = 0; i < lanes.size(); ++i) {
        if (lanes.at(i).isEmpty())
            return i;
    }
    lanes << QString();
    colors << 0;
    return static_cast<int>(lanes.size() - 1);
}

int laneOf(const QList<QString> &lanes, const QString &oid)
{
    return static_cast<int>(lanes.indexOf(oid));
}

int usedWidth(const QList<QString> &lanes)
{
    int width = static_cast<int>(lanes.size());
    while (width > 0 && lanes.at(width - 1).isEmpty())
        --width;
    return width;
}

} // namespace

QList<GitGraphLayout::Row> GitGraphLayout::compute(const QList<GitLog::Commit> &commits)
{
    QList<Row> rows;
    rows.reserve(commits.size());
    QList<QString> lanes;   // oid attendu par chaque voie ; vide : voie libre
    QList<int> colors;
    int nextColor = 0;

    for (const GitLog::Commit &commit : commits) {
        Row row;
        const QList<QString> before = lanes;
        const QList<int> beforeColors = colors;

        // Voie du commit : celle qui l'attend, sinon une nouvelle (tête de branche).
        int column = laneOf(lanes, commit.oid);
        if (column < 0) {
            column = freeLane(lanes, colors);
            lanes[column] = commit.oid;
            colors[column] = nextColor++;
        }
        row.column = column;
        row.color = colors.at(column);

        // Voies qui arrivent sur le commit (plusieurs enfants) ; les autres passent.
        for (int i = 0; i < before.size(); ++i) {
            if (before.at(i).isEmpty())
                continue;
            if (before.at(i) == commit.oid) {
                row.segments << Segment{Segment::In, i, column, beforeColors.at(i)};
                if (i != column)
                    lanes[i].clear();   // voie rejointe : libérée
            }
        }

        // Parents.
        lanes[column].clear();
        for (int p = 0; p < commit.parents.size(); ++p) {
            const QString &parent = commit.parents.at(p);
            int target = laneOf(lanes, parent);
            if (target < 0) {
                if (p == 0) {
                    target = column;   // la ligne continue dans la même voie
                } else {
                    target = freeLane(lanes, colors);
                    colors[target] = nextColor++;
                }
                lanes[target] = parent;
            }
            const Segment out{Segment::Out, column, target, colors.at(target)};
            if (!row.segments.contains(out))
                row.segments << out;
        }

        // Voies qui ne concernent pas ce commit : elles traversent la ligne.
        for (int i = 0; i < before.size(); ++i) {
            if (!before.at(i).isEmpty() && before.at(i) != commit.oid)
                row.segments << Segment{Segment::Through, i, i, beforeColors.at(i)};
        }

        row.width = std::max({usedWidth(before), usedWidth(lanes), column + 1});
        // Les voies libres en bout de liste disparaissent.
        const int used = usedWidth(lanes);
        lanes.resize(used);
        colors.resize(used);
        rows << row;
    }
    return rows;
}

int GitGraphLayout::maxWidth(const QList<Row> &rows)
{
    int width = 0;
    for (const Row &row : rows)
        width = std::max(width, row.width);
    return width;
}
