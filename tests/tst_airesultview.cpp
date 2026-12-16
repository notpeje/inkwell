// Tests d'AiResultView : en-tête, attente, réponse Markdown (HTML brut ignoré), erreur,
// échap pour fermer, ctrl-c laissé au texte.

#include "editor/CodeFont.h"
#include "ui/AiResultView.h"
#include "ui/MarkdownBrowser.h"

#include <QKeyEvent>
#include <QLabel>
#include <QSignalSpy>
#include <QTest>
#include <QTextBrowser>
#include <QTextCursor>

class TestAiResultView : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void attentePuisReponse()
    {
        AiResultView view;
        view.showPending(QStringLiteral("Vérification"), QStringLiteral("main.py, lignes 1 à 3"));
        QCOMPARE(view.title(), QStringLiteral("Vérification"));
        QCOMPARE(view.origin(), QStringLiteral("main.py, lignes 1 à 3"));
        QVERIFY(view.browser()->toPlainText().contains("attente"));

        view.showAnswer(QStringLiteral("**ligne 2 — élevée** : `b / 0`\n\n- un\n- deux"));
        const QString text = view.browser()->toPlainText();
        QVERIFY(text.contains("ligne 2 — élevée : b / 0"));   // Markdown rendu, sans ** ni `
        QVERIFY(!text.contains("**"));
        QVERIFY(text.contains("deux"));
    }

    // Code : police et fond de l'éditeur ; suit le thème.
    void code()
    {
        AiResultView view;
        const Theme theme = Theme::dark();
        view.setTheme(theme);
        view.showAnswer(QStringLiteral("texte `court`\n\n```cpp\nint a;\n```\n"));
        const QTextCursor found = view.browser()->document()->find(QStringLiteral("int a;"));
        QVERIFY(!found.isNull());
        // Fond de l'éditeur, dessiné derrière tout le bloc (donc aussi loin après le texte).
        view.resize(500, 300);
        view.show();
        const QRect line = view.browser()->cursorRect(found);
        const QImage shown = view.browser()->viewport()->grab().toImage();
        QCOMPARE(shown.pixelColor(line.right() + 100, line.center().y()), theme.background);
        QCOMPARE(shown.pixelColor(2, line.center().y()), theme.panelBackground);
        QCOMPARE(found.charFormat().fontFamilies().toStringList().value(0), CodeFont::font().family());
        const QTextCursor plain = view.browser()->document()->find(QStringLiteral("texte"));
        QVERIFY(plain.charFormat().background().style() == Qt::NoBrush);
    }

    void htmlBrutNonInterprete()
    {
        AiResultView view;
        view.showAnswer(QStringLiteral("avant <b>gras</b> <img src=\"/etc/x.png\"> après"));
        // Balises montrées telles quelles, en texte : ni gras, ni image chargée.
        QVERIFY(view.browser()->toPlainText().contains("<b>gras</b>"));
        QVERIFY(!view.browser()->toHtml().contains("<img"));
        QVERIFY(!view.browser()->toHtml().contains("font-weight:700"));
    }

    void erreurEnTexteBrut()
    {
        AiResultView view;
        view.showError(QStringLiteral("IA : erreur 401 : <clé> invalide"));
        QCOMPARE(view.browser()->toPlainText(), QStringLiteral("IA : erreur 401 : <clé> invalide"));
    }

    void echapFerme()
    {
        AiResultView view;
        QSignalSpy close(&view, &AiResultView::closeRequested);
        QKeyEvent overrideEvent(QEvent::ShortcutOverride, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(view.browser(), &overrideEvent);
        QVERIFY(overrideEvent.isAccepted());   // gardé par la page
        QTest::keyClick(view.browser(), Qt::Key_Escape);
        QCOMPARE(close.size(), 1);
    }

    void ctrlCLaisseAuTexte()
    {
        AiResultView view;
        QKeyEvent overrideEvent(QEvent::ShortcutOverride, Qt::Key_C, Qt::ControlModifier);
        overrideEvent.ignore();
        QCoreApplication::sendEvent(view.browser(), &overrideEvent);
        QVERIFY(overrideEvent.isAccepted());   // pas pris par le raccourci core:copy de la fenêtre
    }
};

QTEST_MAIN(TestAiResultView)
#include "tst_airesultview.moc"
