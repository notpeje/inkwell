#include "editor/AppColor.h"

#include "editor/ThemeCatalog.h"

#include <QObject>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>

namespace {

bool isHex(const QString &value)
{
    static const QRegularExpression hex(QStringLiteral("\\A#[0-9a-fA-F]{6}\\z"));
    return hex.match(value).hasMatch();
}

// Luminance relative et contraste (WCAG).
double luminance(const QColor &c)
{
    const auto channel = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
}

double contrast(const QColor &a, const QColor &b)
{
    const double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

// Même teinte : saturation multipliée, clarté décalée.
QColor shade(const QColor &c, double saturation, double lightness)
{
    return QColor::fromHslF(std::max(0.0f, c.hslHueF()),
                            static_cast<float>(std::clamp(c.hslSaturationF() * saturation, 0.0, 1.0)),
                            static_cast<float>(std::clamp(c.lightnessF() + lightness, 0.0, 1.0))).toRgb();
}

// Couleur éclaircie (ou foncée) par petits pas jusqu'au contraste voulu avec l'autre.
QColor readable(QColor c, const QColor &other, double ratio, bool lighter)
{
    for (int i = 0; i < 100 && contrast(c, other) < ratio; ++i)
        c = shade(c, 1.0, lighter ? 0.01 : -0.01);
    return c;
}

Theme tinted(const QColor &wanted)
{
    // Clair ou sombre : le texte qui se lit le mieux sur la couleur demandée.
    const Theme dark = ThemeCatalog::byId(QStringLiteral("cahier"));
    const Theme light = ThemeCatalog::byId(QStringLiteral("papier"));
    const bool isDark = contrast(dark.foreground, wanted) >= contrast(light.foreground, wanted);
    Theme t = isDark ? dark : light;   // texte et couleurs syntaxiques
    const QColor base = readable(wanted, t.foreground, 7.5, !isDark);
    // Décalages de clarté relevés sur les thèmes d'origine.
    const auto pick = [&](double saturation, double onDark, double onLight) {
        return shade(base, saturation, isDark ? onDark : onLight);
    };
    t.name = t.displayName = wanted.name();
    t.url.clear();
    t.background = t.marginBackground = t.foldMargin = base;
    t.windowBackground = shade(base, 1.0, isDark ? -0.3 * base.lightnessF() : -0.06);
    t.panelBackground = pick(1.0, 0.025, -0.025);
    t.currentLine = pick(1.0, 0.03, -0.03);
    t.guides = pick(0.8, 0.08, -0.08);
    t.whitespace = pick(0.7, 0.16, -0.16);
    t.selection = readable(pick(0.8, 0.16, -0.12), t.foreground, 4.0, !isDark);
    t.braceMatch = pick(0.7, 0.23, -0.17);
    t.highlight = readable(pick(0.9, 0.22, -0.14), isDark ? QColor(Qt::white) : t.foreground, 4.5, !isDark);
    t.marginForeground = t.gitIgnored = readable(pick(0.5, 0.35, -0.3), base, 3.0, isDark);
    t.comment = readable(pick(0.6, 0.45, -0.4), t.panelBackground, 4.5, isDark);
    const QColor accent = readable(pick(1.2, 0.5, -0.45), t.panelBackground, 5.0, isDark);
    t.keyword = t.ansi[4] = accent;
    t.ansi[0] = isDark ? t.guides : t.foreground;
    t.ansi[8] = t.marginForeground;
    for (QColor *c : {&t.string, &t.number, &t.operatorColor, &t.preprocessor, &t.definition, &t.error,
                      &t.gitAdded, &t.gitModified, &t.gitConflict, &t.braceBad})
        *c = readable(*c, t.background, 3.5, isDark);
    return t;
}

} // namespace

QList<AppColor::Preset> AppColor::presets()
{
    return {{QObject::tr("Bleu nuit"), QStringLiteral("#152a4a")},
            {QObject::tr("Bleu canard"), QStringLiteral("#113c47")},
            {QObject::tr("Vert sapin"), QStringLiteral("#14382f")},
            {QObject::tr("Olive"), QStringLiteral("#343a1a")},
            {QObject::tr("Chocolat"), QStringLiteral("#40291b")},
            {QObject::tr("Bordeaux"), QStringLiteral("#431a24")},
            {QObject::tr("Prune"), QStringLiteral("#3d1c3f")},
            {QObject::tr("Violet"), QStringLiteral("#2c2156")},
            {QObject::tr("Ardoise"), QStringLiteral("#2a313a")},
            {QObject::tr("Sable"), QStringLiteral("#f5ecd9")},
            {QObject::tr("Ciel"), QStringLiteral("#e3eefa")},
            {QObject::tr("Menthe"), QStringLiteral("#e0f3e8")},
            {QObject::tr("Rose"), QStringLiteral("#fae6ec")}};
}

QString AppColor::original(App app)
{
    switch (app) {
    case App::Notebook: return QStringLiteral("cahier");
    case App::Transfer: return QStringLiteral("transferts");
    case App::Mail: break;
    }
    return QStringLiteral("mail");
}

bool AppColor::isValid(const QString &value)
{
    return isHex(value) || ThemeCatalog::contains(value);
}

QColor AppColor::color(const QString &value)
{
    return isHex(value) ? QColor(value) : ThemeCatalog::byId(value).background;
}

QString AppColor::displayName(const QString &value)
{
    // Les couleurs d'origine y sont aussi, sous leur nom (« Bordeaux » pour le mail).
    const QString hex = color(value).name();
    for (const Preset &preset : presets()) {
        if (preset.value == hex)
            return preset.name;
    }
    return isHex(value) ? hex : ThemeCatalog::byId(value).displayName;
}

Theme AppColor::theme(const QString &value)
{
    return isHex(value) ? tinted(QColor(value)) : ThemeCatalog::byId(value);
}
