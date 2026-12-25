#include "config/Language.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace {

struct Known
{
    const char *code;
    const char *name;
    const char *forAi;
};

constexpr Known known[] = {
    {"fr", "Français", "en français"},
    {"en", "English", "en anglais"},
    {"es", "Español", "en espagnol"},
    {"de", "Deutsch", "en allemand"},
    {"it", "Italiano", "en italien"},
};

const Known *find(const QString &code)
{
    for (const Known &k : known) {
        if (code == QLatin1String(k.code))
            return &k;
    }
    return nullptr;
}

QString catalog(const QString &code)
{
    return QStringLiteral(":/i18n/ik_%1.qm").arg(code);
}

QString currentCode = QStringLiteral("fr");

} // namespace

QStringList Language::codes()
{
    QStringList list;
    for (const Known &k : known) {
        const QString code = QLatin1String(k.code);
        if (code == QLatin1String("fr") || QFileInfo::exists(catalog(code)))
            list << code;
    }
    return list;
}

QString Language::nativeName(const QString &code)
{
    const Known *k = find(code);
    return k ? QString::fromUtf8(k->name) : QString();
}

QString Language::pick(const QString &setting, const QStringList &system)
{
    const QStringList available = codes();
    if (available.contains(setting))
        return setting;
    for (const QString &tag : system) {
        const QString code = tag.section(QLatin1Char('-'), 0, 0).section(QLatin1Char('_'), 0, 0).toLower();
        if (available.contains(code))
            return code;
    }
    const QString fallback = QStringLiteral("en");
    return available.contains(fallback) ? fallback : available.first();
}

void Language::install(QCoreApplication *app, const QString &setting)
{
    static QTranslator *ours = nullptr;   // enfants de l'application
    static QTranslator *qt = nullptr;
    for (QTranslator *old : {ours, qt}) {
        if (old)
            app->removeTranslator(old);
        delete old;
    }
    ours = qt = nullptr;

    const QLocale system = QLocale::system();
    currentCode = pick(setting, system.uiLanguages());
    // Même langue que le système : son pays compte (dates, nombres).
    const QLocale wanted(currentCode);
    QLocale::setDefault(system.language() == wanted.language() ? system : wanted);

    // Boutons des dialogues de Qt : paquet qt6-translations-l10n, facultatif (anglais sinon).
    qt = new QTranslator(app);
    if (qt->load(QStringLiteral("qtbase_") + currentCode, QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app->installTranslator(qt);
    ours = new QTranslator(app);
    if (currentCode != QLatin1String("fr") && ours->load(catalog(currentCode)))
        app->installTranslator(ours);
}

QString Language::current()
{
    return currentCode;
}

QString Language::forAi()
{
    return QString::fromUtf8(find(currentCode)->forAi);
}
