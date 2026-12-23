#include "transfer/RemoteListing.h"

#include "ui/BidiControl.h"

#include <QLocale>
#include <QRegularExpression>

#include <algorithm>

namespace {

constexpr qsizetype MaxLine = 4096;   // un nom fait 255 octets au plus

} // namespace

QList<RemoteEntry> RemoteListing::parse(const QByteArray &output)
{
    // type et droits, liens, propriétaire et groupe (parfois absents), taille, date, nom.
    // Nombres pris en entier (« ++ ») et seulement en début de mot : temps proportionnel à la ligne.
    static const QRegularExpression unixLine(QStringLiteral(
        "^([-dlbcps])[-rwxsStTlL]{9}\\S?\\s++\\d++\\s.*?(?<!\\S)(\\d++)\\s++"
        "([^\\s\\d]{3,5}\\s+\\d{1,2}\\s+(?:\\d{1,2}:\\d{2}|\\d{4})|\\d{4}-\\d{2}-\\d{2}\\s+\\d{2}:\\d{2})\\s(.+)$"));
    static const QRegularExpression dosLine(
        QStringLiteral("^(\\d{2}-\\d{2}-\\d{2,4}\\s+\\d{2}:\\d{2}(?:[AP]M)?)\\s+(<DIR>|\\d+)\\s+(.+)$"));
    QList<RemoteEntry> entries;
    for (QByteArray raw : output.split('\n')) {
        if (raw.endsWith('\r'))
            raw.chop(1);
        if (raw.size() > MaxLine)
            continue;
        const QString line = QString::fromUtf8(raw);
        RemoteEntry entry;
        if (const auto m = unixLine.match(line); m.hasMatch()) {
            const QChar type = m.captured(1).at(0);
            entry.name = m.captured(4);
            entry.size = m.captured(2).toLongLong();
            entry.date = m.captured(3).simplified();
            if (type == QLatin1Char('d')) {
                entry.type = RemoteEntry::Type::Folder;
            } else if (type == QLatin1Char('l')) {
                entry.type = RemoteEntry::Type::Link;
                if (const qsizetype arrow = entry.name.indexOf(QLatin1String(" -> ")); arrow > 0)
                    entry.name.truncate(arrow);
            } else if (type != QLatin1Char('-')) {
                continue;   // périphérique, tube, socket
            }
        } else if (const auto d = dosLine.match(line); d.hasMatch()) {
            entry.name = d.captured(3);
            entry.date = d.captured(1).simplified();
            if (d.captured(2) == QLatin1String("<DIR>"))
                entry.type = RemoteEntry::Type::Folder;
            else
                entry.size = d.captured(2).toLongLong();
        } else {
            continue;   // « total 12 », ligne vide
        }
        if (entry.name == QLatin1String(".") || entry.name == QLatin1String(".."))
            continue;
        entry.usable = isSafeName(entry.name);
        entries << entry;
    }
    return entries;
}

bool RemoteListing::isSafeName(const QString &name)
{
    if (name.isEmpty() || name == QLatin1String(".") || name == QLatin1String("..") || name.contains(QLatin1Char('/')))
        return false;
    return std::none_of(name.begin(), name.end(), [](QChar c) {
        return c.category() == QChar::Other_Control || isBidiControl(c) || c == QChar::ReplacementCharacter;
    });
}

QString RemoteListing::parentPath(const QString &path)
{
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    return slash <= 0 ? QStringLiteral("/") : path.left(slash);
}

QString RemoteListing::join(const QString &dir, const QString &name)
{
    if (dir.endsWith(QLatin1Char('/')))
        return dir + name;
    return dir + QLatin1Char('/') + name;
}

QString RemoteListing::sizeText(qint64 size)
{
    if (size < 1000)
        return QObject::tr("%1 o").arg(size);
    static const QStringList units = {QStringLiteral("ko"), QStringLiteral("Mo"), QStringLiteral("Go"),
                                      QStringLiteral("To")};
    double value = static_cast<double>(size) / 1000;
    qsizetype unit = 0;
    while (value >= 999.5 && unit + 1 < units.size()) {
        value /= 1000;
        ++unit;
    }
    return QLocale().toString(value, 'f', value < 10 ? 1 : 0) + QLatin1Char(' ') + units.at(unit);
}
