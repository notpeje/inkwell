#include "ui/ShortDate.h"

#include <QLocale>

QString ShortDate::format(const QDateTime &time, const QDate &today)
{
    if (!time.isValid())
        return {};
    const QDateTime local = time.toLocalTime();
    if (local.date() == today)
        return local.toString(QStringLiteral("HH:mm"));
    return QLocale().toString(local.date(), local.date().year() == today.year() ? QStringLiteral("d MMM")
                                                                                : QStringLiteral("d MMM yyyy"));
}
