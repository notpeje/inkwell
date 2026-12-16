// Tests de l'aperçu Markdown : rendu, frappe suivie, onglets, liens, images (dossier du
// projet seulement, jamais le réseau ni un fichier spécial).

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "ui/MarkdownBrowser.h"
#include "ui/MarkdownSource.h"
#include "ui/MarkdownView.h"

#include <QAbstractTextDocumentLayout>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextTable>

#include <sys/stat.h>

namespace {

void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

const QString Toggle = QStringLiteral("markdown-preview:toggle");

} // namespace

class TestMarkdownView : public QObject
{
    Q_OBJECT

    static QImage image(MarkdownBrowser &browser, const QString &name)
    {
        return browser.loadResource(QTextDocument::ImageResource, QUrl(name)).value<QImage>();
    }

private Q_SLOTS:
    void fenetre()
    {
        QTemporaryDir tmp;
        writeFile(tmp.filePath("a.md"), "# Titre\n\ntexte **gras**\n");
        writeFile(tmp.filePath("b.md"), "autre\n");
        writeFile(tmp.filePath("c.py"), "x = 1\n");
        MainWindow window(tmp.filePath("config.json"));
        window.show();
        window.openProject(tmp.path());
        window.openFile(tmp.filePath("c.py"));
        QVERIFY(window.commands()->run(Toggle));
        QVERIFY(!window.markdownView());   // pas du Markdown : rien de créé

        window.openFile(tmp.filePath("a.md"));
        QVERIFY(window.commands()->run(Toggle));
        MarkdownView *view = window.markdownView();
        QVERIFY(view && view->isVisible());
        QCOMPARE(view->summary(), QStringLiteral("a.md"));
        QVERIFY(view->browser()->toPlainText().contains(QStringLiteral("texte gras")));

        // Frappe suivie.
        window.editorTabs()->currentEditor()->append(QStringLiteral("\najout `code`\n"));
        QTRY_VERIFY(view->browser()->toPlainText().contains(QStringLiteral("ajout code")));

        // Autre onglet Markdown : suivi ; onglet d'un autre langage : l'aperçu reste.
        window.openFile(tmp.filePath("b.md"));
        QCOMPARE(view->browser()->toPlainText().trimmed(), QStringLiteral("autre"));
        window.openFile(tmp.filePath("c.py"));
        QCOMPARE(view->summary(), QStringLiteral("b.md"));
        QVERIFY(view->isVisible());

        // Une seule page à droite, et une seconde fois : cachée.
        window.openFile(tmp.filePath("b.md"));
        QVERIFY(window.commands()->run(Toggle));
        QVERIFY(view->isHidden());
        QVERIFY(window.commands()->run(Toggle));
        QVERIFY(view->isVisible());
        QTest::keyClick(view->browser(), Qt::Key_Escape);
        QVERIFY(view->isHidden());
    }

    void fermeeAvecSonOnglet()
    {
        QTemporaryDir tmp;
        writeFile(tmp.filePath("a.md"), "a\n");
        MainWindow window(tmp.filePath("config.json"));
        window.show();
        window.openFile(tmp.filePath("a.md"));
        QVERIFY(window.commands()->run(Toggle));
        window.editorTabs()->closeCurrentTab();
        QTRY_VERIFY(window.markdownView()->isHidden());
    }

    void liens()
    {
        QTemporaryDir tmp;
        QVERIFY(QDir(tmp.path()).mkpath(QStringLiteral("projet/docs")));
        const QString root = QFileInfo(tmp.filePath("projet")).canonicalFilePath();
        writeFile(root + "/docs/a b.md", "x\n");
        writeFile(root + "/LISEZ.md", "x\n");
        writeFile(tmp.filePath("secret.txt"), "x\n");
        QVERIFY(QFile::link(tmp.filePath("secret.txt"), root + "/lien.txt"));
        auto local = [&root](const char *url) {
            return MarkdownBrowser::localFile(QUrl(QString::fromLatin1(url)), root + "/docs", root);
        };
        QCOMPARE(local("a%20b.md#titre"), root + "/docs/a b.md");
        QCOMPARE(local("../LISEZ.md"), root + "/LISEZ.md");
        QCOMPARE(local("/LISEZ.md"), root + "/LISEZ.md");
        for (const char *refused : {"../../secret.txt", "../lien.txt", "/etc/passwd", "file:///etc/passwd",
                                    "//serveur/a.md", "absent.md", ".", "http://x/LISEZ.md"})
            QVERIFY2(local(refused).isEmpty(), refused);

        writeFile(root + "/docs/page.md", "# Un titre, été\n\n# Un titre, été\n");
        EditorTab editor;
        QVERIFY(editor.load(root + "/docs/page.md"));
        MarkdownView view;
        view.setEditor(&editor, root);
        QSignalSpy open(&view, &MarkdownView::openRequested);
        QSignalSpy external(&view, &MarkdownView::externalRequested);
        QSignalSpy message(&view, &MarkdownView::message);
        auto click = [&view](const char *url) { Q_EMIT view.browser()->anchorClicked(QUrl(QString::fromUtf8(url))); };
        click("../LISEZ.md");
        QCOMPARE(open.size(), 1);
        click("https://example.org");
        QCOMPARE(external.size(), 1);
        click("#un-titre-été-1");
        QCOMPARE(message.size(), 0);
        for (const char *refused : {"#absent", "file:///etc/passwd", "javascript:alert(1)", "../../secret.txt"})
            click(refused);
        QCOMPARE(message.size(), 4);
        QCOMPARE(open.size(), 1);
        QCOMPARE(external.size(), 1);
    }

    void images()
    {
        QTemporaryDir tmp;
        QVERIFY(QDir(tmp.path()).mkpath(QStringLiteral("projet")));
        const QString root = tmp.filePath("projet");
        QImage big(3000, 30, QImage::Format_RGB32);
        big.fill(Qt::red);
        QVERIFY(big.save(root + "/grande.png"));
        QVERIFY(big.save(tmp.filePath("dehors.png")));
        writeFile(root + "/a.svg", "<svg xmlns='http://www.w3.org/2000/svg' width='90' height='90'/>");
        QCOMPARE(::mkfifo(QFile::encodeName(root + "/tube.png").constData(), 0600), 0);

        MarkdownBrowser browser;
        browser.resize(400, 300);
        browser.show();
        browser.showMarkdown(QStringLiteral("x"), root, root);
        const QImage shown = image(browser, QStringLiteral("grande.png"));
        QVERIFY2(shown.width() > 50 && shown.width() <= 400, qPrintable(QString::number(shown.width())));   // ramenée à la page
        QCOMPARE(shown.pixelColor(5, 0), QColor(Qt::red));
        // Refusées : un cadre, jamais un résultat vide (Qt ouvrirait le chemin lui-même).
        for (const QString &name : {QStringLiteral("../dehors.png"), tmp.filePath("dehors.png"), QStringLiteral("a.svg"),
                                    QStringLiteral("tube.png"), QStringLiteral("https://example.org/a.png")})
            QCOMPARE(image(browser, name).width(), 20);
        // Rendu complet avec un tube : ne bloque pas.
        browser.showMarkdown(QStringLiteral("![a](%1) ![b](tube.png)").arg(root + "/tube.png"), root, root);
        browser.grab();
        browser.showMarkdown(QStringLiteral("![a](grande.png)"));   // sans dossier (IA) : rien
        QCOMPARE(image(browser, QStringLiteral("grande.png")).width(), 20);
    }

    void tableau()
    {
        MarkdownBrowser browser;
        browser.showMarkdown(QStringLiteral("texte\n\n| A | B |\n|---|---|\n| 1 | 2 |\n"));
        auto *table = qobject_cast<QTextTable *>(browser.document()->rootFrame()->childFrames().value(0));
        QVERIFY(table);
        const QTextTableCell cell = table->cellAt(0, 0);
        QCOMPARE(cell.firstCursorPosition().block().text(), QStringLiteral("A"));   // pas de ligne vide avant
        QCOMPARE(cell.lastCursorPosition().charFormat().fontWeight(), int(QFont::Bold));
        QCOMPARE(table->cellAt(1, 1).firstCursorPosition().block().text(), QStringLiteral("2"));
    }

    // Texte préparé : commentaires et ajouts de Pandoc, jamais dans le code.
    void source_data()
    {
        QTest::addColumn<QString>("in");
        QTest::addColumn<QString>("out");
        auto row = [](const char *name, const char *in, const char *out) {
            QTest::newRow(name) << QString::fromUtf8(in) << QString::fromUtf8(out);
        };
        row("commentaire", "a <!-- x --> b", "a  b");
        row("commentaire avec code", "<!--\n```python\nx\n-->\n# T", "\n# T");
        row("deux commentaires", "<!-- a --><!-- b\nc -->d", "d");
        row("commentaire non fermé", "a <!-- b\nc", "a <!-- b\nc");
        row("commentaire en code", "`<!-- x -->`", "`<!-- x -->`");
        row("bloc de code", "```\n<!-- x -->\n::: {.a}\n![](a){width=1}\n```", "```\n<!-- x -->\n::: {.a}\n![](a){width=1}\n```");
        row("marques plus longues", "````\n```\n<!-- x -->\n````\n<!-- y -->z", "````\n```\n<!-- x -->\n````\nz");
        row("code indenté", "a\n\n    <!-- x -->\n    ::: b\n\nc", "a\n\n    <!-- x -->\n    ::: b\n\nc");
        row("image en liste", "- a\n\n    ![](b.png)", "- a\n\n    ![image](b.png)");
        row("langage du bloc", "```{.python .x}\na {.b}\n```", "```python\na {.b}\n```");
        row("largeur", "![](a.png){width=2.54cm}", "![image](a.png#w=96)");
        row("pourcentage", "![x](<a b.png> \"t\"){#f width=50%}", "![x](<a b.png#wp=50> \"t\")");
        row("titre", "# T {#id .c}", "# T");
        row("lien et texte", "[a](b){.c} [d]{.e} `f`{.g}", "[a](b) d `f`");
        row("accolades ordinaires", "{a} {x: 1} f(x){y} [z]", "{a} {x: 1} f(x){y} [z]");
        row("::: seul", "a\n:::\nb", "a\n:::\nb");
        row("en-tête", "---\na: \"<!-- b -->\"\n---\nc", "---\na: \"<!-- b -->\"\n---\nc");
        row("vide", "", "");
    }

    void source()
    {
        QFETCH(QString, in);
        QFETCH(QString, out);
        QCOMPARE(MarkdownSource::prepare(in), out);
    }

    void sourceTordueRapide()
    {
        QElapsedTimer clock;
        clock.start();
        for (const char *piece : {"<!--", "![", "`", "{#a", "[a]{.b ", "![a](b", "<!--\n", "``` \n", "::: a\n"})
            MarkdownSource::prepare(QString::fromLatin1(piece).repeated(50'000));
        QVERIFY2(clock.elapsed() < 10'000, qPrintable(QString::number(clock.elapsed())));
    }

    // Qt laissait des paragraphes sans hauteur après les retouches de style.
    void toutEstVisible()
    {
        MarkdownBrowser browser;
        browser.resize(500, 400);
        browser.show();
        const QString part = QStringLiteral("## Titre\n\ntexte `code`\n\n```\nx\ny\n```\n\n1. a\n2. b\n\n"
                                            "::: {.corrige #c1}\n\n> note\n\n```\nz\n```\n\n:::\n\n| A |\n|---|\n| 1 |\n\n");
        browser.showMarkdown(part.repeated(20));
        int labels = 0;
        for (QTextBlock b = browser.document()->begin(); b.isValid(); b = b.next()) {
            if (!b.text().isEmpty())
                QVERIFY2(browser.document()->documentLayout()->blockBoundingRect(b).height() > 5, qPrintable(b.text()));
            labels += b.text() == QStringLiteral("corrige · c1");
        }
        QCOMPARE(labels, 20);
        QVERIFY(!browser.toPlainText().contains(QStringLiteral(":::")));
        browser.grab();
    }

    void couleursDuCode()
    {
        const Theme theme = Theme::byName(QStringLiteral("dracula"));
        MarkdownBrowser browser;
        browser.setTheme(theme);
        browser.showMarkdown(QStringLiteral("```python\ndef été(x):\n```\n```resultat\ndef rien\n```\n\n"
                                            "```\n>>> \"é\" if 1 else 2\nif sortie\n```\n\nif texte\n"));
        auto color = [&browser](const char *text) {
            return browser.document()->find(QString::fromUtf8(text)).charFormat().foreground().color();
        };
        QCOMPARE(color("def"), theme.keyword);
        QCOMPARE(color("else"), theme.keyword);
        QCOMPARE(color("\"é\""), theme.string);
        QVERIFY(color("def rien") != theme.keyword);
        QVERIFY(color("if sortie") != theme.keyword);
        QVERIFY(color("if texte") != theme.keyword);
        // Thème changé : recoloré.
        const Theme light = Theme::light();
        browser.setTheme(light);
        QCOMPARE(color("def"), light.keyword);
    }

    void largeurDImage()
    {
        QTemporaryDir tmp;
        QImage small(100, 10, QImage::Format_RGB32);
        small.fill(Qt::red);
        QVERIFY(small.save(tmp.filePath("p.png")));
        MarkdownBrowser browser;
        browser.resize(400, 300);
        browser.show();
        browser.showMarkdown(QStringLiteral("![](p.png)"), tmp.path(), tmp.path());
        QCOMPARE(image(browser, QStringLiteral("p.png")).width(), 100);
        QCOMPARE(image(browser, QStringLiteral("p.png#w=200")).size(), QSize(200, 20));
        QVERIFY(image(browser, QStringLiteral("p.png#w=99999")).width() <= 400);   // jamais plus que la page
    }

    void defilementGarde()
    {
        MarkdownBrowser browser;
        browser.resize(300, 200);
        browser.show();
        const QString text = QStringLiteral("paragraphe\n\n").repeated(200);
        browser.showMarkdown(text);
        browser.verticalScrollBar()->setValue(500);
        browser.showMarkdown(text + QStringLiteral("fin\n"));
        QCOMPARE(browser.verticalScrollBar()->value(), 500);
    }
};

QTEST_MAIN(TestMarkdownView)
#include "tst_markdownview.moc"
