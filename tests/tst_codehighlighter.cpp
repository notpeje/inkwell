// Tests de CodeHighlighter : langages, positions en UTF-16, sessions « >>> », cache.

#include "editor/CodeHighlighter.h"

#include <QTest>

namespace {

// Morceau de code coloré par chaque passage d'une couleur.
QStringList colored(const QList<CodeHighlighter::Span> &spans, const QString &code, const QColor &color)
{
    QStringList out;
    for (const CodeHighlighter::Span &s : spans) {
        if (s.color == color)
            out << code.mid(s.start, s.length);
    }
    return out;
}

} // namespace

class TestCodeHighlighter : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void langages()
    {
        QCOMPARE(CodeHighlighter::languageForTag(QStringLiteral("python")), QStringLiteral("python"));
        QCOMPARE(CodeHighlighter::languageForTag(QStringLiteral("PY")), QStringLiteral("python"));
        QCOMPARE(CodeHighlighter::languageForTag(QStringLiteral("c++")), QStringLiteral("cpp"));
        QCOMPARE(CodeHighlighter::languageForTag(QStringLiteral("sh")), QStringLiteral("bash"));
        QCOMPARE(CodeHighlighter::languageForTag(QStringLiteral("yml")), QStringLiteral("yaml"));
        QVERIFY(CodeHighlighter::languageForTag(QStringLiteral("resultat")).isEmpty());
        QVERIFY(CodeHighlighter::languageForTag(QString()).isEmpty());
    }

    void positions()
    {
        CodeHighlighter h;
        const Theme theme = Theme::dark();
        const QString code = QStringLiteral("x = \"é€😀\"  # été\nif x:");   // 2, 3 et 4 octets
        const auto spans = h.highlight(QStringLiteral("python"), code);
        QCOMPARE(colored(spans, code, theme.string), QStringList{QStringLiteral("\"é€😀\"")});
        QCOMPARE(colored(spans, code, theme.keyword), QStringList{QStringLiteral("if")});
        const QString single = QStringLiteral("if a == 'b':");
        QCOMPARE(colored(h.highlight(QStringLiteral("python"), single), single, theme.string), QStringList{QStringLiteral("'b'")});
        QVERIFY(h.highlight(QStringLiteral("resultat"), code).isEmpty());
        QVERIFY(h.highlight(QStringLiteral("python"), QString(CodeHighlighter::MaxCodeSize + 1, QLatin1Char('1'))).isEmpty());
        QVERIFY(h.highlight(QStringLiteral("python"), QString()).isEmpty());
    }

    void session()
    {
        CodeHighlighter h;
        const Theme theme = Theme::dark();
        const QString code = QStringLiteral(">>> for c in \"ab\":\n...     print(c)\n...\na\nif\n... if\n>>> if");
        const auto spans = h.highlight(QString(), code);
        QCOMPARE(colored(spans, code, theme.string), QStringList{QStringLiteral("\"ab\"")});
        const QStringList keywords = colored(spans, code, theme.keyword);
        QVERIFY(keywords.contains(QStringLiteral("for")));
        QCOMPARE(keywords.count(QStringLiteral("if")), 1);   // résultats : pas colorés
        QCOMPARE(colored(spans, code, theme.comment).count(QStringLiteral(">>>")), 2);
        QVERIFY(h.highlight(QString(), QStringLiteral("if x:")).isEmpty());   // langage inconnu
    }

    void memeResultatApresCache()
    {
        CodeHighlighter h;
        const QString code = QStringLiteral("def f(): pass");
        const auto spans = h.highlight(QStringLiteral("python"), code);
        QVERIFY(!spans.isEmpty());
        h.endPass();
        QCOMPARE(h.highlight(QStringLiteral("python"), code), spans);
        h.endPass();
        h.endPass();   // oublié, puis recalculé
        QCOMPARE(h.highlight(QStringLiteral("python"), code), spans);
        h.setTheme(Theme::light());
        QVERIFY(h.highlight(QStringLiteral("python"), code) != spans);
    }
};

QTEST_MAIN(TestCodeHighlighter)
#include "tst_codehighlighter.moc"
