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

} // namespace

NoteTableFilter::NoteTableFilter(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    m_collator.setNumericMode(true);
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
    return m_collator.compare(a, b) < 0;
}
