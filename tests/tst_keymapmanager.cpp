// Tests de KeymapManager : notation des touches, défauts, surcharges de config.json.

#include "app/CommandRegistry.h"
#include "app/KeymapManager.h"
#include "config/ConfigTemplate.h"
#include "config/JsonText.h"

#include <QAction>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QTest>

namespace {

QJsonObject json(const char *text)
{
    return QJsonDocument::fromJson(text).object();
}

QKeySequence keys(const char *portable)
{
    return QKeySequence::fromString(QString::fromLatin1(portable), QKeySequence::PortableText);
}

// Registre avec toutes les commandes des raccourcis par défaut (sans effet).
struct Fixture {
    CommandRegistry registry;
    KeymapManager keymap{&registry};

    Fixture()
    {
        for (const KeymapManager::Binding &b : KeymapManager::defaultBindings())
            registry.add(b.first, b.first, {});
        registry.add(QStringLiteral("test:sans-raccourci"), QStringLiteral("Sans raccourci"), {});
    }
};

} // namespace

class TestKeymapManager : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void notation_data()
    {
        QTest::addColumn<QString>("atom");
        QTest::addColumn<QKeySequence>("expected");
        QTest::newRow("lettre") << "ctrl-s" << keys("Ctrl+S");
        QTest::newRow("majuscule") << "Ctrl-Shift-K" << keys("Ctrl+Shift+K");
        QTest::newRow("ordre des modificateurs") << "shift-ctrl-k" << keys("Ctrl+Shift+K");
        QTest::newRow("alt flèche") << "alt-up" << keys("Alt+Up");
        QTest::newRow("trois modificateurs") << "ctrl-alt-shift-down" << keys("Ctrl+Alt+Shift+Down");
        QTest::newRow("fonction") << "f5" << keys("F5");
        QTest::newRow("f12") << "ctrl-f12" << keys("Ctrl+F12");
        QTest::newRow("antislash") << "ctrl-\\" << keys("Ctrl+\\");
        QTest::newRow("barre oblique") << "ctrl-/" << keys("Ctrl+/");
        QTest::newRow("moins") << "ctrl--" << keys("Ctrl+-");
        QTest::newRow("moins seul") << "-" << keys("-");
        QTest::newRow("plus") << "ctrl-+" << keys("Ctrl++");
        QTest::newRow("virgule") << "ctrl-," << keys("Ctrl+,");
        QTest::newRow("crochet") << "ctrl-]" << keys("Ctrl+]");
        QTest::newRow("échap") << "escape" << keys("Esc");
        QTest::newRow("entrée") << "ctrl-enter" << keys("Ctrl+Return");
        QTest::newRow("pages") << "ctrl-pagedown" << keys("Ctrl+PgDown");
        QTest::newRow("tab") << "ctrl-tab" << keys("Ctrl+Tab");
        QTest::newRow("espace") << "ctrl-space" << keys("Ctrl+Space");
        QTest::newRow("suppr") << "shift-delete" << keys("Shift+Del");
        QTest::newRow("super") << "super-e" << keys("Meta+E");
        QTest::newRow("enchaînement") << "ctrl-k ctrl-u" << keys("Ctrl+K, Ctrl+U");
        QTest::newRow("espaces autour") << "  ctrl-k   u " << keys("Ctrl+K, U");
    }
    void notation()
    {
        QFETCH(QString, atom);
        QFETCH(QKeySequence, expected);
        QVERIFY(!expected.isEmpty());
        QCOMPARE(KeymapManager::parse(atom), expected);
    }

    void notationInvalide_data()
    {
        QTest::addColumn<QString>("atom");
        QTest::newRow("vide") << "";
        QTest::newRow("modificateur seul") << "ctrl-";
        QTest::newRow("modificateur inconnu") << "hyper-k";
        QTest::newRow("modificateur doublé") << "ctrl-ctrl-k";
        QTest::newRow("touche inconnue") << "ctrl-bidule";
        QTest::newRow("f99") << "f99";
        QTest::newRow("format Qt") << "Ctrl+S";
        QTest::newRow("cinq frappes") << "a b c d e";
    }
    void notationInvalide()
    {
        QFETCH(QString, atom);
        QVERIFY(KeymapManager::parse(atom).isEmpty());
    }

    void defautsValidesEtSansConflit()
    {
        QSet<QString> ids;
        QSet<QKeySequence> used;
        for (const KeymapManager::Binding &b : KeymapManager::defaultBindings()) {
            QVERIFY2(!ids.contains(b.first), qPrintable(b.first));
            ids.insert(b.first);
            for (const QString &k : b.second) {
                const QKeySequence seq = KeymapManager::parse(k);
                QVERIFY2(!seq.isEmpty(), qPrintable(k));
                QVERIFY2(!used.contains(seq), qPrintable(k));
                used.insert(seq);
            }
        }
    }

    void defautsPoses()
    {
        Fixture f;
        QVERIFY(f.keymap.apply().isEmpty());
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("core:save")), QList<QKeySequence>{keys("Ctrl+S")});
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("core:redo")),
                 (QList<QKeySequence>{keys("Ctrl+Y"), keys("Ctrl+Shift+Z")}));
        QVERIFY(f.keymap.shortcuts(QStringLiteral("test:sans-raccourci")).isEmpty());
        QVERIFY(f.keymap.shortcuts(QStringLiteral("x:inconnue")).isEmpty());
    }

    void defautDeCommandeNonEnregistreeIgnore()
    {
        CommandRegistry registry;
        registry.add(QStringLiteral("core:save"), QStringLiteral("Enregistrer"), {});
        KeymapManager keymap(&registry);
        QVERIFY(keymap.apply().isEmpty());
        QCOMPARE(keymap.shortcuts(QStringLiteral("core:save")), QList<QKeySequence>{keys("Ctrl+S")});
    }

    void surchargeTexteEtListe()
    {
        Fixture f;
        const QStringList w = f.keymap.apply(json(R"({
            "core:save": "f2",
            "core:redo": ["ctrl-shift-y", "alt-r"],
            "test:sans-raccourci": "ctrl-k ctrl-t"
        })"));
        QVERIFY2(w.isEmpty(), qPrintable(w.join(QLatin1Char('\n'))));
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("core:save")), QList<QKeySequence>{keys("F2")});
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("core:redo")),
                 (QList<QKeySequence>{keys("Ctrl+Shift+Y"), keys("Alt+R")}));
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("test:sans-raccourci")),
                 QList<QKeySequence>{keys("Ctrl+K, Ctrl+T")});
        // Les autres commandes gardent leurs défauts.
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("core:close")), (QList<QKeySequence>{keys("Ctrl+W"), keys("Ctrl+F4")}));
    }

    void surchargeVideRetireLeRaccourci()
    {
        Fixture f;
        QVERIFY(f.keymap.apply(json(R"({"core:save": "", "core:redo": []})")).isEmpty());
        QVERIFY(f.keymap.shortcuts(QStringLiteral("core:save")).isEmpty());
        QVERIFY(f.keymap.shortcuts(QStringLiteral("core:redo")).isEmpty());
    }

    void reappliquerRevientAuxDefauts()
    {
        Fixture f;
        f.keymap.apply(json(R"({"core:save": "f2"})"));
        f.keymap.apply();   // la surcharge a été retirée de config.json
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("core:save")), QList<QKeySequence>{keys("Ctrl+S")});
    }

    void toucheSurchargeeRetireeDesDefautsDesAutres()
    {
        Fixture f;
        QVERIFY(f.keymap.apply(json(R"({"test:sans-raccourci": "ctrl-s"})")).isEmpty());
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("test:sans-raccourci")), QList<QKeySequence>{keys("Ctrl+S")});
        QVERIFY(f.keymap.shortcuts(QStringLiteral("core:save")).isEmpty());
        // Échange de deux raccourcis.
        Fixture g;
        QVERIFY(g.keymap.apply(json(R"({"core:copy": "ctrl-x", "core:cut": "ctrl-c"})")).isEmpty());
        QCOMPARE(g.keymap.shortcuts(QStringLiteral("core:copy")), QList<QKeySequence>{keys("Ctrl+X")});
        QCOMPARE(g.keymap.shortcuts(QStringLiteral("core:cut")), QList<QKeySequence>{keys("Ctrl+C")});
    }

    void deuxSurchargesSurLaMemeTouche()
    {
        Fixture f;
        const QStringList w = f.keymap.apply(json(R"({"core:save": "f2", "core:close": "f2"})"));
        QCOMPARE(w.size(), 1);
        QVERIFY(w.first().contains(QLatin1String("core:save")));   // « déjà attribué à core:close »
        QVERIFY(w.first().contains(QLatin1String("core:close")));
        // Ordre alphabétique : core:close garde f2, core:save n'a plus rien.
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("core:close")), QList<QKeySequence>{keys("F2")});
        QVERIFY(f.keymap.shortcuts(QStringLiteral("core:save")).isEmpty());
    }

    void surchargesFautivesIgnorees()
    {
        Fixture f;
        const QStringList w = f.keymap.apply(json(R"({
            "x:inconnue": "f2",
            "core:save": "ctrl-bidule",
            "core:close": 3,
            "core:redo": ["ctrl-r", 4]
        })"));
        QCOMPARE(w.size(), 4);
        QVERIFY(w.join(QLatin1Char('\n')).contains(QLatin1String("x:inconnue")));
        QVERIFY(w.join(QLatin1Char('\n')).contains(QLatin1String("ctrl-bidule")));
        // Défauts conservés pour les commandes à la surcharge fautive.
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("core:save")), QList<QKeySequence>{keys("Ctrl+S")});
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("core:close")), (QList<QKeySequence>{keys("Ctrl+W"), keys("Ctrl+F4")}));
        QCOMPARE(f.keymap.shortcuts(QStringLiteral("core:redo")).size(), 2);
    }

    void aideDansLeFichierDeConfig()
    {
        Fixture f;
        const QByteArray help = f.keymap.configHelp();
        for (const QString &id : f.registry.ids())
            QVERIFY2(help.contains(id.toUtf8()), qPrintable(id));
        QVERIFY(help.contains("ctrl-y, ctrl-shift-z"));
        for (const QByteArray &line : help.split('\n'))
            QVERIFY(line.isEmpty() || line.startsWith("  //"));

        // Le fichier généré avec cette aide reste du JSON valide.
        const QByteArray file = ConfigTemplate::full(help);
        QVERIFY(file.contains(help));
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(JsonText::stripComments(file), &err);
        QCOMPARE(err.error, QJsonParseError::NoError);
        QVERIFY(doc.object().value(QLatin1String("keymap")).isObject());
    }
};

QTEST_MAIN(TestKeymapManager)
#include "tst_keymapmanager.moc"
