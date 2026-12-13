// Tests du choix du langage (ctrl-shift-l, grammar-selector de Pulsar) : langage forcé sur
// l'onglet (prioritaire sur l'extension, gardé après rechargement et « enregistrer sous »,
// retour à la détection), popup (éléments, marque « actuel », choix), vraie frappe dans la
// fenêtre, et alt-f3 qui garde « toutes les occurrences ».

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "editor/LexerFactory.h"
#include "editor/MultiCursor.h"
#include "ui/FuzzyItemDelegate.h"
#include "ui/LanguageSelector.h"

#include <Qsci/qscilexer.h>

#include <QFile>
#include <QLineEdit>
#include <QListView>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

QString writeFile(const QTemporaryDir &dir, const QString &name, const QByteArray &bytes)
{
    const QString path = dir.filePath(name);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write(bytes);
    return path;
}

QString shortcutOf(const FuzzyPopup *popup, int row)
{
    return popup->list()->model()->index(row, 0).data(FuzzyItemDelegate::ShortcutRole).toString();
}

QString detailOf(const FuzzyPopup *popup, int row)
{
    return popup->list()->model()->index(row, 0).data(FuzzyItemDelegate::DetailRole).toString();
}

} // namespace

class TestLanguageSelector : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_config;

    QString configPath() const { return m_config.filePath(QStringLiteral("config.json")); }

private Q_SLOTS:
    void langageForcePrioritaire()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, QStringLiteral("notes.py"), "x = 1\n");
        EditorTab e;
        QVERIFY(e.load(path));
        QCOMPARE(e.language(), QStringLiteral("python"));
        QVERIFY(!e.isLanguageForced());

        QSignalSpy spy(&e, &EditorTab::languageChanged);
        e.forceLanguage(QStringLiteral("markdown"));
        QCOMPARE(e.language(), QStringLiteral("markdown"));
        QVERIFY(e.isLanguageForced());
        QVERIFY(e.lexer());
        QCOMPARE(QString::fromLatin1(e.lexer()->language()), QStringLiteral("Markdown"));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(e.commentSyntax().line, QString());   // syntaxe du langage forcé

        // Gardé après rechargement et changement d'extension.
        QVERIFY(e.reload());
        QCOMPARE(e.language(), QStringLiteral("markdown"));
        QVERIFY(e.saveAs(dir.filePath(QStringLiteral("notes.sh"))));
        QCOMPARE(e.language(), QStringLiteral("markdown"));

        // Retour à la détection : l'extension actuelle.
        e.clearForcedLanguage();
        QVERIFY(!e.isLanguageForced());
        QCOMPARE(e.language(), QStringLiteral("bash"));
    }

    void texteBrutEtInconnu()
    {
        QTemporaryDir dir;
        EditorTab e;
        QVERIFY(e.load(writeFile(dir, QStringLiteral("a.cpp"), "int x;\n")));
        e.forceLanguage(QString());
        QVERIFY(e.isLanguageForced());
        QVERIFY(e.language().isEmpty());
        QVERIFY(!e.lexer());

        e.forceLanguage(QStringLiteral("klingon"));   // ignoré
        QVERIFY(e.language().isEmpty());

        // Un onglet sans titre accepte aussi un langage.
        EditorTab untitled;
        untitled.forceLanguage(QStringLiteral("python"));
        QCOMPARE(untitled.language(), QStringLiteral("python"));
        QCOMPARE(untitled.commentSyntax().line, QStringLiteral("#"));
    }

    void popupDesLangages()
    {
        QTemporaryDir dir;
        MainWindow window(configPath());
        window.openFile(writeFile(dir, QStringLiteral("a.json"), "{}\n"));
        EditorTab *e = window.editorTabs()->currentEditor();
        QVERIFY(e);
        QVERIFY(!window.languageSelector());   // créée à la demande

        QVERIFY(window.commands()->run(QStringLiteral("grammar-selector:show")));
        LanguageSelector *selector = window.languageSelector();
        QVERIFY(selector && selector->isOpen());
        QCOMPARE(selector->editor(), e);
        // Détection automatique (marquée, avec ce qu'elle donne), texte brut, puis les langages.
        QCOMPARE(selector->rowCount(), 2 + static_cast<int>(LexerFactory::languageIds().size()));
        QCOMPARE(selector->rowText(0), QStringLiteral("Détection automatique"));
        QCOMPARE(detailOf(selector, 0), QStringLiteral("JSON"));
        QCOMPARE(shortcutOf(selector, 0), QStringLiteral("actuel"));
        QCOMPARE(selector->rowText(1), QStringLiteral("Texte brut"));
        QCOMPARE(selector->rowText(2), QStringLiteral("Ansible"));

        QTest::keyClicks(selector->field(), QStringLiteral("yaml"));
        QCOMPARE(selector->rowText(0), QStringLiteral("YAML"));
        QTest::keyClick(selector->field(), Qt::Key_Return);
        QVERIFY(!selector->isOpen());
        QCOMPARE(e->language(), QStringLiteral("yaml"));
        QVERIFY(e->isLanguageForced());

        // Réouverte : le langage forcé est marqué, plus la détection.
        window.commands()->run(QStringLiteral("grammar-selector:show"));
        QVERIFY(shortcutOf(selector, 0).isEmpty());
        const int yaml = static_cast<int>(selector->ids().indexOf(QStringLiteral("yaml")));
        QCOMPARE(shortcutOf(selector, yaml), QStringLiteral("actuel"));
        // Même commande : la ferme.
        window.commands()->run(QStringLiteral("grammar-selector:show"));
        QVERIFY(!selector->isOpen());

        // Retour à la détection automatique.
        window.commands()->run(QStringLiteral("grammar-selector:show"));
        QTest::keyClick(selector->field(), Qt::Key_Return);
        QVERIFY(!e->isLanguageForced());
        QCOMPARE(e->language(), QStringLiteral("json"));
    }

    void sansEditeurRienNeSOuvre()
    {
        MainWindow window(configPath());
        while (window.editorTabs()->count() > 0)
            window.editorTabs()->closeTab(0);
        QVERIFY(!window.editorTabs()->currentEditor());
        window.commands()->run(QStringLiteral("grammar-selector:show"));
        QVERIFY(!window.languageSelector() || !window.languageSelector()->isOpen());
    }

    void vraiesFrappes()
    {
        QTemporaryDir dir;
        MainWindow window(configPath());
        window.openFile(writeFile(dir, QStringLiteral("a.txt"), "foo foo foo\n"));
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        EditorTab *e = window.editorTabs()->currentEditor();
        e->setFocus();

        QTest::keyClick(e, Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
        LanguageSelector *selector = window.languageSelector();
        QVERIFY(selector && selector->isOpen());
        QCOMPARE(MultiCursor::ranges(e).size(), 1);   // plus « toutes les occurrences »
        QCOMPARE(e->text(), QStringLiteral("foo foo foo\n"));   // ni « supprimer la ligne » de Scintilla
        QTest::keyClick(selector->field(), Qt::Key_Escape);
        QVERIFY(!selector->isOpen());

        // alt-f3 garde « toutes les occurrences ».
        e->setFocus();
        e->setSelection(0, 0, 0, 3);
        QTest::keyClick(e, Qt::Key_F3, Qt::AltModifier);
        QCOMPARE(MultiCursor::ranges(e).size(), 3);
    }
};

QTEST_MAIN(TestLanguageSelector)
#include "tst_languageselector.moc"
