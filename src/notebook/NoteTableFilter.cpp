#include "notebook/NoteTableFilter.h"

#include <algorithm>

namespace {

QString folded(const QString &text)
{
    QString out;
    for (const QChar c : text.normalized(QString::NormalizationForm_D))
        if (c.category() != QChar::Mark_NonSpacing)
            out += c;
    return out.toCaseFolded();
}

// Morceaux de chiffres ou de non-chiffres : « v10b » donne « v », « 10 », « b ».
QStringList chunks(const QString &text)
{
    QStringList out;
    for (const QChar c : text) {
        if (out.isEmpty() || out.last().back().isDigit() != c.isDigit())
            out.append(QString());
        out.last() += c;
    }
    return out;
}

// Deux nombres écrits en chiffres, de longueur quelconque, par valeur.
int compareDigits(const QString &a, const QString &b)
{
    auto significant = [](const QString &s) {
        qsizetype i = 0;
        while (i < s.size() - 1 && s.at(i) == QLatin1Char('0'))
            ++i;
        return QStringView(s).mid(i);
    };
    const QStringView x = significant(a), y = significant(b);
    if (x.size() != y.size())
        return x.size() < y.size() ? -1 : 1;
    return x.compare(y);
}

} // namespace

NoteTableFilter::NoteTableFilter(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    m_collator.setCaseSensitivity(Qt::CaseInsensitive);
    setDynamicSortFilter(false);   // une fiche ne saute pas ailleurs pendant qu'on la remplit
}

void NoteTableFilter::setText(const QString &text)
{
    const QStringList words = folded(text).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words == m_words)
        return;
    m_words = words;
    invalidateFilter();
}

bool NoteTableFilter::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    if (m_words.isEmpty())
        return true;
    QString text;
    for (int c = 0; c < sourceModel()->columnCount(parent); ++c)
        text += sourceModel()->index(row, c, parent).data().toString() + QLatin1Char('\n');
    text = folded(text);
    return std::all_of(m_words.cbegin(), m_words.cend(), [&text](const QString &w) { return text.contains(w); });
}

bool NoteTableFilter::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    const QString a = left.data().toString(), b = right.data().toString();
    if (a.isEmpty() != b.isEmpty())
        return (sortOrder() == Qt::AscendingOrder) == b.isEmpty();
    return compare(a, b) < 0;
}

// Le mode numérique de QCollator ne marche pas dans toutes les langues (rien en « C », langue par
// défaut d'un serveur) : les nombres sont comparés ici, le reste par QCollator.
int NoteTableFilter::compare(const QString &a, const QString &b) const
{
    const QStringList x = chunks(a), y = chunks(b);
    for (qsizetype i = 0; i < std::min(x.size(), y.size()); ++i) {
        const bool digits = x.at(i).front().isDigit() && y.at(i).front().isDigit();
        if (const int c = digits ? compareDigits(x.at(i), y.at(i)) : m_collator.compare(x.at(i), y.at(i)); c != 0)
            return c;
    }
    if (x.size() != y.size())
        return x.size() < y.size() ? -1 : 1;
    return m_collator.compare(a, b);
}
