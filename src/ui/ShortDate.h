#pragma once

// Date courte d'une ligne de liste (commit, mail).

#include <QDateTime>
#include <QString>

namespace ShortDate {

// « 14:05 » le jour même, « 13 déc. » la même année, sinon « 13 déc. 2025 » ; heure
// locale ; vide si la date est invalide.
QString format(const QDateTime &time, const QDate &today = QDate::currentDate());

} // namespace ShortDate
