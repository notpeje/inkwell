#include "terminal/TerminalColorScheme.h"

#include "editor/Theme.h"

#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

QColor mix(const QColor &a, const QColor &b, double ratio)
{
    // ratio de a, le reste de b.
    auto channel = [ratio](int x, int y) { return int(x * ratio + y * (1.0 - ratio) + 0.5); };
    return QColor(channel(a.red(), b.red()), channel(a.green(), b.green()), channel(a.blue(), b.blue()));
}

QByteArray section(const QByteArray &name, const QColor &color)
{
    return "[" + name + "]\nColor=" + QByteArray::number(color.red()) + ','
           + QByteArray::number(color.green()) + ',' + QByteArray::number(color.blue()) + "\n\n";
}

} // namespace

QString TerminalColorScheme::defaultDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)
           + QStringLiteral("/inkwell/terminal");
}

QByteArray TerminalColorScheme::content(const Theme &theme)
{
    // Versions « pâles » (texte estompé, SGR 2) : à mi-chemin vers le fond.
    QByteArray out;
    for (int i = 0; i < 8; ++i) {
        const QByteArray name = "Color" + QByteArray::number(i);
        out += section(name, theme.ansi[i]);
        out += section(name + "Intense", theme.ansi[i + 8]);
        out += section(name + "Faint", mix(theme.ansi[i], theme.panelBackground, 0.6));
    }
    out += section("Background", theme.panelBackground);
    out += section("BackgroundIntense", theme.panelBackground);
    out += section("BackgroundFaint", theme.panelBackground);
    out += section("Foreground", theme.foreground);
    out += section("ForegroundIntense", theme.isDark ? theme.foreground.lighter(120)
                                                     : theme.foreground.darker(130));
    out += section("ForegroundFaint", mix(theme.foreground, theme.panelBackground, 0.6));
    out += "[General]\nDescription=Inkwell " + theme.displayName.toUtf8() + "\nOpacity=1\n";
    return out;
}

QString TerminalColorScheme::ensureFile(const Theme &theme, const QString &dir, QString *error)
{
    const QString path = dir + QLatin1Char('/') + theme.name + QStringLiteral(".colorscheme");
    const QByteArray data = content(theme);
    QFile current(path);
    if (current.open(QIODevice::ReadOnly) && current.readAll() == data)
        return path;
    if (!QDir().mkpath(dir)) {
        if (error)
            *error = QObject::tr("dossier %1 impossible à créer").arg(dir);
        return {};
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        if (error)
            *error = file.errorString();
        return {};
    }
    return path;
}
