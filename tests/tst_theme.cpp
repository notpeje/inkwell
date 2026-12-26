// Tests des thèmes (ThemeCatalog) : catalogue complet, couleurs lisibles, application
// aux éditeurs et au terminal, liste commentée de config.json.

#include "editor/AppColor.h"
#include "editor/LexerFactory.h"
#include "editor/Theme.h"
#include "editor/ThemeCatalog.h"
#include "terminal/TerminalColorScheme.h"

#include <Qsci/qscilexer.h>
#include <Qsci/qsciscintilla.h>

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QSet>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <memory>

namespace {

// Rapport de contraste WCAG entre deux couleurs (1 à 21).
double contrast(const QColor &a, const QColor &b)
{
    auto luminance = [](const QColor &c) {
        auto channel = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
    };
    const double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

} // namespace

class TestTheme : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void catalogue()
    {
        const QStringList ids = ThemeCatalog::ids();
        QCOMPARE(ids.size(), 20);
        QCOMPARE(ids.first(), QStringLiteral("dark"));
        QCOMPARE(ids.at(1), QStringLiteral("light"));
        QCOMPARE(QSet<QString>(ids.begin(), ids.end()).size(), ids.size());   // pas de doublon
        for (const QString &id : ids) {
            QVERIFY(ThemeCatalog::contains(id));
            const Theme t = ThemeCatalog::byId(id);
            QCOMPARE(t.name, id);
            QVERIFY(!t.displayName.isEmpty());
            // Sans lien : thème propre à Inkwell.
            QVERIFY(t.url.isEmpty() || t.url.startsWith(QLatin1String("https://")));
        }
        // Inconnu : thème par défaut, Minuit.
        QCOMPARE(ThemeCatalog::defaultId(), QStringLiteral("minuit"));
        QVERIFY(ThemeCatalog::contains(ThemeCatalog::defaultId()));
        QVERIFY(!ThemeCatalog::contains(QStringLiteral("violet")));
        QVERIFY(!ThemeCatalog::contains(QString()));
        QCOMPARE(ThemeCatalog::byId(QStringLiteral("violet")).name, QStringLiteral("minuit"));
        QCOMPARE(Theme::byName(QStringLiteral("nord")).displayName, QStringLiteral("Nord"));
        QCOMPARE(Theme::light().name, QStringLiteral("light"));
    }

    void couleursLisibles_data()
    {
        QTest::addColumn<QString>("id");
        for (const QString &id : ThemeCatalog::ids())
            QTest::newRow(qPrintable(id)) << id;
    }
    void couleursLisibles()
    {
        QFETCH(QString, id);
        const Theme t = ThemeCatalog::byId(id);
        const QList<QColor> all = {t.background, t.foreground, t.caret, t.selection, t.currentLine,
                                   t.marginBackground, t.marginForeground, t.foldMargin, t.braceMatch,
                                   t.braceBad, t.guides, t.whitespace, t.findMatch, t.windowBackground,
                                   t.panelBackground, t.highlight, t.gitAdded, t.gitModified,
                                   t.gitConflict, t.gitIgnored, t.comment, t.keyword, t.string,
                                   t.number, t.operatorColor, t.preprocessor, t.definition, t.error};
        for (const QColor &c : all)
            QVERIFY(c.isValid() && c.alpha() == 255);
        for (const QColor &c : t.ansi)
            QVERIFY(c.isValid() && c.alpha() == 255);

        // Sombre ou clair : d'après le fond.
        QCOMPARE(t.isDark, t.background.lightness() < 128);
        // Texte lisible sur l'éditeur et dans l'arborescence.
        QVERIFY2(contrast(t.foreground, t.background) >= 4.5, qPrintable(id));
        QVERIFY2(contrast(t.foreground, t.panelBackground) >= 4.5, qPrintable(id));
        // Rôles syntaxiques distincts du fond ; commentaires et marges plus discrets.
        for (const QColor &c : {t.keyword, t.string, t.number, t.operatorColor, t.preprocessor,
                                t.definition, t.error, t.gitAdded, t.gitModified, t.gitConflict})
            QVERIFY2(contrast(c, t.background) >= 2.5, qPrintable(id + QLatin1Char(' ') + c.name()));
        QVERIFY(contrast(t.comment, t.background) >= 2.0);
        QVERIFY(contrast(t.marginForeground, t.background) >= 2.0);
        // Sélection et ligne courante visibles.
        QVERIFY(t.selection != t.background);
        QVERIFY(t.currentLine != t.background);
        // Élément sélectionné de l'arborescence lisible (texte de la palette).
        const QPalette p = t.applicationPalette();
        QVERIFY2(contrast(p.color(QPalette::HighlightedText), p.color(QPalette::Highlight)) >= 3.0, qPrintable(id));
        QCOMPARE(p.color(QPalette::Base), t.panelBackground);
        // Accent (dossier ouvert de l'arbre) visible sur le panneau.
        QCOMPARE(p.color(QPalette::Accent), t.accent());
        QVERIFY2(contrast(t.accent(), t.panelBackground) >= 2.5, qPrintable(id));
    }

    void couleursDesApplis()
    {
        for (const char *bad : {"", "violet", "#12345", "#1234567", "123456", "#12345g", "#123456\n"})
            QVERIFY2(!AppColor::isValid(QLatin1String(bad)), bad);
        for (const auto app : {AppColor::App::Notebook, AppColor::App::Agents})
            QVERIFY(ThemeCatalog::contains(AppColor::original(app)));
        QCOMPARE(AppColor::theme(QStringLiteral("nord")).background, ThemeCatalog::byId(QStringLiteral("nord")).background);
        QCOMPARE(AppColor::displayName(QStringLiteral("agents")), QStringLiteral("Vert sapin"));
        QCOMPARE(AppColor::displayName(QStringLiteral("#3d1c3f")), QStringLiteral("Prune"));
        QCOMPARE(AppColor::displayName(QStringLiteral("nord")), QStringLiteral("Nord"));
        QCOMPARE(AppColor::displayName(QStringLiteral("#ABCDEF")), QStringLiteral("#abcdef"));
        // Un seul « Chocolat » : la couleur proposée est le thème ; l'ancien brun n'en porte plus le nom.
        QCOMPARE(AppColor::displayName(QStringLiteral("chocolat")), QStringLiteral("Chocolat"));
        QCOMPARE(AppColor::displayName(QStringLiteral("#40291b")), QStringLiteral("#40291b"));
        QCOMPARE(AppColor::theme(QStringLiteral("chocolat")).foreground,
                 ThemeCatalog::byId(QStringLiteral("chocolat")).foreground);
        QVERIFY(std::ranges::any_of(AppColor::presets(), [](const AppColor::Preset &preset) {
            return preset.value == QLatin1String("chocolat");
        }));
        // Couleurs proposées : reprises telles quelles.
        for (const AppColor::Preset &preset : AppColor::presets()) {
            QVERIFY(AppColor::isValid(preset.value));
            QCOMPARE(AppColor::theme(preset.value).background, AppColor::color(preset.value));
        }
        // N'importe quelle couleur donne une appli lisible, y compris gris, vifs et extrêmes.
        for (int r = 0; r <= 255; r += 51) {
            for (int g = 0; g <= 255; g += 51) {
                for (int b = 0; b <= 255; b += 51) {
                    const QString value = QColor(r, g, b).name();
                    const Theme t = AppColor::theme(value);
                    const QPalette p = t.applicationPalette();
                    for (const QColor &back : {t.background, t.panelBackground, t.windowBackground})
                        QVERIFY2(contrast(t.foreground, back) >= 4.5, qPrintable(value + QLatin1Char(' ') + back.name()));
                    QVERIFY2(contrast(p.color(QPalette::HighlightedText), t.highlight) >= 4.4, qPrintable(value));
                    QVERIFY2(contrast(t.foreground, t.selection) >= 3.0, qPrintable(value));
                    for (const QColor &c : {t.accent(), t.comment, t.string, t.number, t.definition, t.error,
                                            t.operatorColor, t.preprocessor, t.gitAdded, t.gitModified, t.gitConflict})
                        QVERIFY2(contrast(c, t.background) >= 3.0, qPrintable(value + QLatin1Char(' ') + c.name()));
                    QVERIFY2(t.selection != t.background && t.highlight != t.panelBackground, qPrintable(value));
                }
            }
        }
    }

    void appliqueSansErreur()
    {
        // Chaque thème sur chaque lexer, puis sur l'éditeur.
        const QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        for (const QString &id : ThemeCatalog::ids()) {
            const Theme t = ThemeCatalog::byId(id);
            for (const QString &language : LexerFactory::languageIds()) {
                QsciScintilla editor;
                std::unique_ptr<QsciLexer> lexer(LexerFactory::createLexer(language, nullptr));
                if (!lexer)
                    continue;
                t.applyToLexer(lexer.get(), font);
                QCOMPARE(lexer->paper(0), t.background);
                editor.setLexer(lexer.get());
                t.applyToEditor(&editor);
                editor.setLexer(nullptr);
            }
            QsciScintilla plain;
            t.applyToEditor(&plain);
            QCOMPARE(plain.SendScintilla(QsciScintillaBase::SCI_STYLEGETBACK, 0L),
                     long(t.background.red() | t.background.green() << 8 | t.background.blue() << 16));
        }
    }

    void schemaDuTerminal()
    {
        const Theme t = ThemeCatalog::byId(QStringLiteral("gruvbox-dark"));
        QTemporaryDir dir;
        const QString path = TerminalColorScheme::ensureFile(t, dir.path());
        QCOMPARE(path, dir.filePath(QStringLiteral("gruvbox-dark.colorscheme")));

        // Format de Konsole : fond des panneaux, texte et 16 couleurs du thème.
        QSettings scheme(path, QSettings::IniFormat);
        auto color = [&scheme](const QString &group) {
            const QStringList rgb = scheme.value(group + QStringLiteral("/Color")).toStringList();
            return rgb.size() == 3 ? QColor(rgb[0].toInt(), rgb[1].toInt(), rgb[2].toInt()) : QColor();
        };
        QCOMPARE(color(QStringLiteral("Background")), t.panelBackground);
        QCOMPARE(color(QStringLiteral("Foreground")), t.foreground);
        for (int i = 0; i < 8; ++i) {
            QCOMPARE(color(QStringLiteral("Color%1").arg(i)), t.ansi[i]);
            QCOMPARE(color(QStringLiteral("Color%1Intense").arg(i)), t.ansi[i + 8]);
            QVERIFY(color(QStringLiteral("Color%1Faint").arg(i)).isValid());
        }
        // [General] est la racine pour QSettings : clé sans groupe.
        QCOMPARE(scheme.value(QStringLiteral("Description")).toString(), QStringLiteral("Inkwell Gruvbox Dark"));

        // Contenu inchangé : fichier pas réécrit ; abîmé : réécrit.
        const QDateTime written = QFileInfo(path).lastModified();
        QTest::qWait(20);
        QCOMPARE(TerminalColorScheme::ensureFile(t, dir.path()), path);
        QCOMPARE(QFileInfo(path).lastModified(), written);
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("abîmé");
        }
        QCOMPARE(TerminalColorScheme::ensureFile(t, dir.path()), path);
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), TerminalColorScheme::content(t));

        // Dossier impossible : chemin vide et message.
        QString error;
        QVERIFY(TerminalColorScheme::ensureFile(t, path + QStringLiteral("/sous"), &error).isEmpty());
        QVERIFY(!error.isEmpty());
    }

    void listeDeLaConfig()
    {
        // Une ligne par thème : identifiant entre guillemets, nom, sombre/clair, lien.
        const QStringList lines = QString::fromUtf8(ThemeCatalog::configHelp()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), ThemeCatalog::ids().size());
        for (int i = 0; i < lines.size(); ++i) {
            const Theme t = ThemeCatalog::byId(ThemeCatalog::ids().at(i));
            const QString &line = lines.at(i);
            QVERIFY(line.startsWith(QLatin1String("  //   \"") + t.name + QLatin1Char('"')));
            QVERIFY(line.contains(t.displayName + (t.isDark ? QStringLiteral(" (sombre)") : QStringLiteral(" (clair)"))));
            const QString link = t.url.isEmpty() ? QStringLiteral("propre à Inkwell") : t.url;
            QVERIFY(line.endsWith(link));
            // Colonnes alignées : le lien commence au même endroit sur chaque ligne.
            QCOMPARE(line.indexOf(link), lines.first().indexOf(QLatin1String("https://")));
        }
    }
};

QTEST_MAIN(TestTheme)
#include "tst_theme.moc"
