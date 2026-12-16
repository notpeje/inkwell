#include "git/LineDiff.h"

#include <QHash>

#include <algorithm>
#include <vector>

QStringList LineDiff::split(const QString &text)
{
    QStringList lines = text.split(QLatin1Char('\n'));
    for (QString &line : lines) {
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
    }
    return lines;
}

QList<LineDiff::Hunk> LineDiff::compute(const QStringList &before, const QStringList &after)
{
    // Début et fin communs : mis de côté (le cas courant ne laisse que quelques lignes).
    const int oldSize = static_cast<int>(before.size());
    const int newSize = static_cast<int>(after.size());
    int head = 0;
    while (head < oldSize && head < newSize && before.at(head) == after.at(head))
        ++head;
    int tail = 0;
    while (tail < oldSize - head && tail < newSize - head && before.at(oldSize - 1 - tail) == after.at(newSize - 1 - tail))
        ++tail;
    const int n = oldSize - head - tail;
    const int m = newSize - head - tail;
    if (n == 0 && m == 0)
        return {};
    if (n == 0 || m == 0)
        return {Hunk{head, n, head, m}};

    // Lignes numérotées : comparées ensuite en temps constant.
    QHash<QString, int> ids;
    auto number = [&ids, head](const QStringList &lines, int count) {
        std::vector<int> out(static_cast<size_t>(count));
        for (int i = 0; i < count; ++i) {
            const int next = static_cast<int>(ids.size());
            int &id = ids[lines.at(head + i)];   // 0 : ligne nouvelle
            if (id == 0)
                id = next + 1;
            out[static_cast<size_t>(i)] = id;
        }
        return out;
    };
    const std::vector<int> a = number(before, n);
    const std::vector<int> b = number(after, m);

    // v[k] : plus grand x atteint sur la diagonale k = x - y ; une copie par étape pour
    // retrouver le chemin (2d + 3 cases à l'étape d).
    const int limit = std::min(n + m, MaxEdits);
    std::vector<std::vector<int>> trace;
    std::vector<int> v(static_cast<size_t>(2 * limit + 3), 0);
    const int origin = limit + 1;
    auto at = [origin](int k) { return static_cast<size_t>(origin + k); };
    int found = -1;
    for (int d = 0; d <= limit && found < 0; ++d) {
        trace.emplace_back(v.begin() + origin - d - 1, v.begin() + origin + d + 2);
        for (int k = -d; k <= d; k += 2) {
            int x = k == -d || (k != d && v[at(k - 1)] < v[at(k + 1)]) ? v[at(k + 1)] : v[at(k - 1)] + 1;
            int y = x - k;
            while (x < n && y < m && x >= 0 && y >= 0 && a[static_cast<size_t>(x)] == b[static_cast<size_t>(y)]) {
                ++x;
                ++y;
            }
            v[at(k)] = x;
            if (x >= n && y >= m) {
                found = d;
                break;
            }
        }
    }
    if (found < 0)
        return {Hunk{head, n, head, m}};

    // Remontée : une suppression ou un ajout par étape, regroupés quand ils se touchent.
    QList<Hunk> hunks;   // du dernier au premier
    auto add = [&hunks, head](int x, int y, bool removed) {
        if (!hunks.isEmpty()) {
            Hunk &h = hunks.last();
            if (h.oldStart == head + x + (removed ? 1 : 0) && h.newStart == head + y + (removed ? 0 : 1)) {
                h.oldStart = head + x;
                h.newStart = head + y;
                ++(removed ? h.oldCount : h.newCount);
                return;
            }
        }
        hunks << Hunk{head + x, removed ? 1 : 0, head + y, removed ? 0 : 1};
    };
    int x = n;
    int y = m;
    for (int d = found; d > 0; --d) {
        const std::vector<int> &before_ = trace[static_cast<size_t>(d)];   // v avant l'étape d
        auto old = [&before_, d](int k) { return before_[static_cast<size_t>(k + d + 1)]; };
        const int k = x - y;
        const bool down = k == -d || (k != d && old(k - 1) < old(k + 1));   // ajout
        const int previousX = old(down ? k + 1 : k - 1);
        const int previousY = previousX - (down ? k + 1 : k - 1);
        add(previousX, previousY, !down);
        x = previousX;
        y = previousY;
    }
    std::reverse(hunks.begin(), hunks.end());
    return hunks;
}
