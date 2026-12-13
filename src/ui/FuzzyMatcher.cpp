#include "ui/FuzzyMatcher.h"

#include <algorithm>
#include <limits>

namespace {

constexpr double Lowest = -std::numeric_limits<double>::infinity();

// Lettre comparée sans casse ni accent : « É » → « e » (décomposition canonique).
QChar fold(QChar c)
{
    if (c.unicode() < 128)
        return QChar(c.unicode() >= 'A' && c.unicode() <= 'Z' ? c.unicode() + 32 : c.unicode());
    if (c.decompositionTag() == QChar::Canonical)
        c = c.decomposition().at(0);
    return c.toLower();
}

// Bonus d'une lettre selon le caractère qui la précède (début de mot, de chemin…).
double bonusFor(QChar prev, QChar c)
{
    if (prev == QLatin1Char('/'))
        return FuzzyMatcher::BonusSlash;
    if (prev == QLatin1Char('.'))
        return FuzzyMatcher::BonusDot;
    if (prev.isLower() && c.isUpper())
        return FuzzyMatcher::BonusCapital;
    if (!prev.isLetterOrNumber() && c.isLetterOrNumber())
        return FuzzyMatcher::BonusWord;   // « _ », « - », espace, « : »…
    return 0.0;
}

} // namespace

FuzzyMatcher::FuzzyMatcher(const QString &query, Mode mode)
    : m_mode(mode)
{
    for (QChar c : query) {
        if (!c.isSpace())
            m_query += fold(c);
    }
}

bool FuzzyMatcher::matchesFrom(const QString &text, qsizetype from) const
{
    qsizetype i = 0;
    for (qsizetype j = from; j < text.size() && i < m_query.size(); ++j) {
        if (fold(text.at(j)) == m_query.at(i))
            ++i;
    }
    return i == m_query.size();
}

bool FuzzyMatcher::matches(const QString &text) const
{
    return matchesFrom(text, 0);
}

qsizetype FuzzyMatcher::fileNameStart(const QString &text) const
{
    return m_mode == Mode::Path ? text.lastIndexOf(QLatin1Char('/')) + 1 : 0;
}

std::optional<double> FuzzyMatcher::score(const QString &text) const
{
    if (m_query.isEmpty())
        return 0.0;
    if (!matches(text))
        return std::nullopt;
    std::optional<double> best = compute(text, 0, nullptr);
    const qsizetype name = fileNameStart(text);
    if (name > 0 && matchesFrom(text, name)) {
        const std::optional<double> inName = compute(text, name, nullptr);
        if (inName && (!best || *inName + BonusFileName > *best))
            best = *inName + BonusFileName;
    }
    return best;
}

QList<int> FuzzyMatcher::positions(const QString &text) const
{
    QList<int> result;
    if (m_query.isEmpty() || !matches(text))
        return result;
    const std::optional<double> full = compute(text, 0, &result);
    const qsizetype name = fileNameStart(text);
    if (name > 0 && matchesFrom(text, name)) {
        QList<int> inName;
        const std::optional<double> s = compute(text, name, &inName);
        if (s && (!full || *s + BonusFileName > *full))
            result = inName;
    }
    return result;
}

std::optional<double> FuzzyMatcher::compute(const QString &text, qsizetype from, QList<int> *positions) const
{
    const qsizetype n = m_query.size();
    const qsizetype m = text.size() - from;
    if (n == 0 || m < n)
        return std::nullopt;
    if (m > MaxLength) {
        // Texte démesuré : pas de calcul quadratique, correspondance au score minimal.
        if (positions) {
            qsizetype i = 0;
            for (qsizetype j = from; j < text.size() && i < n; ++j) {
                if (fold(text.at(j)) == m_query.at(i)) {
                    *positions << static_cast<int>(j);
                    ++i;
                }
            }
        }
        return static_cast<double>(MaxLength) * GapInner;
    }

    // D[i][j] : meilleur score avec la lettre i du motif placée exactement en j.
    // M[i][j] : meilleur score pour les i+1 premières lettres dans les j+1 premiers caractères.
    const auto size = static_cast<std::size_t>(n * m);
    m_d.assign(size, Lowest);
    m_m.assign(size, Lowest);
    m_bonus.resize(static_cast<std::size_t>(m));
    QChar prev = QLatin1Char('/');   // début du texte : comme après un « / »
    for (qsizetype j = 0; j < m; ++j) {
        const QChar c = text.at(from + j);
        m_bonus[static_cast<std::size_t>(j)] = bonusFor(prev, c);
        prev = c;
    }
    auto at = [m](qsizetype i, qsizetype j) { return static_cast<std::size_t>(i * m + j); };

    for (qsizetype i = 0; i < n; ++i) {
        const QChar q = m_query.at(i);
        const double gap = i == n - 1 ? GapTrailing : GapInner;
        double prevScore = Lowest;
        for (qsizetype j = 0; j < m; ++j) {
            double d = Lowest;
            if (fold(text.at(from + j)) == q) {
                if (i == 0)
                    d = static_cast<double>(j) * GapLeading + m_bonus[static_cast<std::size_t>(j)];
                else if (j > 0)
                    d = std::max(m_m[at(i - 1, j - 1)] + m_bonus[static_cast<std::size_t>(j)],
                                 m_d[at(i - 1, j - 1)] + Consecutive);
            }
            m_d[at(i, j)] = d;
            prevScore = std::max(d, prevScore + gap);
            m_m[at(i, j)] = prevScore;
        }
    }
    const double result = m_m[at(n - 1, m - 1)];
    if (result == Lowest)
        return std::nullopt;

    if (positions) {
        // Remontée : pour chaque lettre, en partant de la fin, la position qui donne le score.
        QList<int> found(n);
        bool mustMatch = false;   // la lettre suivante est consécutive : celle-ci est imposée
        qsizetype j = m - 1;
        for (qsizetype i = n - 1; i >= 0; --i) {
            for (; j >= 0; --j) {
                const double d = m_d[at(i, j)];
                if (d != Lowest && (mustMatch || d == m_m[at(i, j)])) {
                    mustMatch = i > 0 && j > 0 && d == m_d[at(i - 1, j - 1)] + Consecutive;
                    found[i] = static_cast<int>(from + j);
                    --j;
                    break;
                }
            }
        }
        *positions = found;
    }
    return result;
}
