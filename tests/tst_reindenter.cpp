// Tests de Reindenter, avec la coloration d'un vrai éditeur : chaque famille de langages,
// ce qui ne doit pas bouger, et les refus.

#include "editor/EditorTab.h"
#include "editor/LineOps.h"

#include <QTest>

using Status = Reindenter::Status;

namespace {

QString text(const char *s)
{
    return QString::fromUtf8(s);
}

// Texte réindenté ; « refus » si rien n'a été fait.
QString reindent(const char *language, const QString &source)
{
    EditorTab e;
    e.forceLanguage(QString::fromLatin1(language));
    e.setText(source);
    if (LineOps::reindent(&e, e.language()) != Status::Done)
        return e.text() == source ? QStringLiteral("refus") : QStringLiteral("refus, mais texte modifié");
    return e.text();
}

// Le même texte, sans les blancs de début de ligne.
QString flattened(const QString &source)
{
    QStringList lines = source.split(QLatin1Char('\n'));
    for (QString &l : lines) {
        while (l.startsWith(QLatin1Char(' ')) || l.startsWith(QLatin1Char('\t')))
            l.remove(0, 1);
    }
    return lines.join(QLatin1Char('\n'));
}

} // namespace

class TestReindenter : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // Texte propre : inchangé ; indentation effacée : retrouvée.
    void retrouver_data()
    {
        QTest::addColumn<QByteArray>("language");
        QTest::addColumn<QString>("clean");
        QTest::newRow("cpp") << QByteArray("cpp") << text(
            "namespace {\n\nclass A : public B\n{\n    Q_OBJECT\n\npublic:\n    A();\n\nprivate:\n    int m_x = 0;\n};\n\n"
            "template<typename T>\nint f(int a)\n{\n    if (a)\n        return 1;\n    else\n        g();\n"
            "    for (int i = 0; i < a; ++i) {\n        h([a] {\n            k(a);\n        });\n    }\n"
            "    switch (a) {\n    case 1: {\n        g();\n        break;\n    }\n    default:\n        return 2;\n    }\n"
            "    return 3;\n}\n\n} // namespace\n");
        QTest::newRow("else imbriqué") << QByteArray("c") << text(
            "void f()\n{\n    if (a)\n        if (b)\n            x();\n        else\n            y();\n    else\n        z();\n    t();\n}\n");
        QTest::newRow("javascript") << QByteArray("javascript") << text(
            "const a = {\n    b: 1,\n    c: [\n        1,\n        2\n    ],\n    d() {\n        return /[{]/;\n    }\n}\n"
            "import { b } from 'c'\nconst d = [1]\nfoo()\nbar(() => {\n    x()\n    y()\n})\n");
        QTest::newRow("json") << QByteArray("json") << text(
            "{\n    // note {\n    \"a\": [\n        1,\n        { \"b\": \"}\" }\n    ],\n    \"c\": {}\n}\n");
        QTest::newRow("css") << QByteArray("css") << text(
            "a:hover,\nb {\n    color: red;\n}\n\n@media print {\n    p {\n        margin: 0\n    }\n}\n");
        QTest::newRow("bash") << QByteArray("bash") << text(
            "f() {\n    if [ -n \"$1\" ]; then\n        echo done\n    elif true; then\n        echo fi\n    else\n"
            "        for x in a b; do\n            echo \"${x}\"\n        done\n    fi\n}\n"
            "case \"$1\" in\n    a|b)\n        f\n        ;;\n    *) f ;;\nesac\nt=(\n    if\n    b\n)\n");
        QTest::newRow("cmake") << QByteArray("cmake") << text(
            "if(A)\n    set(B\n        c\n        d\n    )\nelseif(C)\n    foreach(x ${L})\n        f(${x})\n    endforeach()\nendif()\n");
        QTest::newRow("html") << QByteArray("html") << text(
            "<!DOCTYPE html>\n<html>\n<body>\n    <ul>\n        <li>a\n        <li>b <b>c</b>\n    </ul>\n    <br>\n"
            "    <p>\n        texte\n    </p>\n</body>\n</html>\n");
        QTest::newRow("xml") << QByteArray("xml") << text(
            "<?xml version=\"1.0\"?>\n<a>\n    <!-- <z> -->\n    <b c=\"1>2\"/>\n    <d>\n        <e>x</e>\n    </d>\n</a>\n");
    }

    void retrouver()
    {
        QFETCH(QByteArray, language);
        QFETCH(QString, clean);
        QCOMPARE(reindent(language.constData(), clean), clean);
        QCOMPARE(reindent(language.constData(), flattened(clean)), clean);
    }

    // Mal indenté → attendu, stable au second passage.
    void corriger_data()
    {
        QTest::addColumn<QByteArray>("language");
        QTest::addColumn<QString>("source");
        QTest::addColumn<QString>("expected");
        auto row = [](const char *name, const char *language, const char *source, const char *expected) {
            QTest::newRow(name) << QByteArray(language) << text(source) << text(expected);
        };
        row("alignement gardé", "cpp",
            "void f()\n{\n  int a = g(1,\n            2);\n  x = a\n    + b;\n}\n",
            "void f()\n{\n    int a = g(1,\n              2);\n    x = a\n      + b;\n}\n");
        row("chaînes à la suite", "cpp", "f(\n\"a\"\n\"b\",\nc);\n", "f(\n    \"a\"\n    \"b\",\n    c);\n");
        row("lambda sur sa propre ligne", "cpp",
            "f(a,\n  [] {\nb();\n});\n", "f(a,\n  [] {\n      b();\n  });\n");
        row("condition sur deux lignes", "cpp",
            "if (a\n    && b) {\nc();\n}\n", "if (a\n    && b) {\n    c();\n}\n");
        row("chaîne brute", "cpp",
            "void f()\n{\ng(R\"(\n a {\n)\");\nh();\n}\n", "void f()\n{\n    g(R\"(\n a {\n)\");\n    h();\n}\n");
        row("commentaire de bloc", "cpp",
            "{\n/* a {\n * b\n */\nc();\n}\n", "{\n    /* a {\n     * b\n     */\n    c();\n}\n");
        row("commentaire de fin prolongé", "cpp",
            "{\n  a(); // un\n       // deux\n}\n", "{\n    a(); // un\n         // deux\n}\n");
        row("préprocesseur", "cpp",
            "void f()\n{\n#if A\nif (x) {\n#else\nif (y) {\n  #endif\ng();\n}\n}\n",
            "void f()\n{\n#if A\n    if (x) {\n#else\n    if (y) {\n  #endif\n        g();\n    }\n}\n");
        row("namespace et case indentés", "cpp",
            "namespace a {\n  void f() {\n    switch (x) {\n      case 1:\n        g();\n    }\n  }\n}\n",
            "namespace a {\n    void f() {\n        switch (x) {\n            case 1:\n                g();\n        }\n    }\n}\n");
        row("gabarit JavaScript", "javascript",
            "function f() {\nreturn `\n {\n  a`;\n}\n", "function f() {\n    return `\n {\n  a`;\n}\n");
        row("chaînage", "javascript", "a\n.b()\n.c();\nd();\n", "a\n    .b()\n    .c();\nd();\n");
        row("heredoc", "bash",
            "if a; then\ncat <<EOF\n  if x\nEOF\nb \\\nc\nfi\n",
            "if a; then\n    cat <<EOF\n  if x\nEOF\n    b \\\n        c\nfi\n");
        row("redirection collée", "bash",
            "while read x; do\ny\ndone<<EOF\n a\nEOF\nz\n", "while read x; do\n    y\ndone<<EOF\n a\nEOF\nz\n");
        row("crochets CMake", "cmake",
            "if(A)\nset(B [[\n x(\n]])\nc()\nendif()\n", "if(A)\n    set(B [[\n x(\n]])\n    c()\nendif()\n");
        row("commentaire entre crochets CMake", "cmake",
            "if(A)\n#[=[ l'un \"\n endif()\n]=]\nb(\"\\\"(\")\nendif()\n",
            "if(A)\n    #[=[ l'un \"\n endif()\n]=]\n    b(\"\\\"(\")\nendif()\n");
        row("pre et script", "html",
            "<div>\n<pre>\n a\n  <b>b</b>\n</pre>\n<script>\nif (a) {\n  b();\n}\n</script>\n</div>\n",
            "<div>\n    <pre>\n a\n  <b>b</b>\n</pre>\n    <script>\n        if (a) {\n          b();\n        }\n    </script>\n</div>\n");
        row("attributs", "html",
            "<div>\n<a href=\"x\"\n   class=\"y\">\nz\n</a>\n</div>\n",
            "<div>\n    <a href=\"x\"\n       class=\"y\">\n        z\n    </a>\n</div>\n");
        row("python", "python",
            "def f(a,\n      b):\n  # note\n  if a:\n     return \"\"\"\n x\n\"\"\"\n  else:\n   b = [1,\n        2]\n  # fin\nx = 1\n",
            "def f(a,\n      b):\n    # note\n    if a:\n        return \"\"\"\n x\n\"\"\"\n    else:\n        b = [1,\n             2]\n    # fin\nx = 1\n");
        row("python, tabulations", "python", "if a:\n\tif b:\n\t\tc\n", "if a:\n    if b:\n        c\n");
        row("yaml", "yaml",
            "a:\n    b: 1\n    # note\n    c:\n    - d: |\n          x\n            y\n      e: [1,\n          2]\n    - f\ng: 1\n",
            "a:\n  b: 1\n  # note\n  c:\n  - d: |\n      x\n        y\n    e: [1,\n        2]\n  - f\ng: 1\n");
        row("yaml, tabulation dans un texte", "yaml",
            "a: |\n    b\n    \tc\n", "a: |\n  b\n  \tc\n");
        row("ansible", "ansible",
            "- name: a\n  apt:\n      name: \"{{ b }}\"\n  when: c\n", "- name: a\n  apt:\n    name: \"{{ b }}\"\n  when: c\n");
    }

    void corriger()
    {
        QFETCH(QByteArray, language);
        QFETCH(QString, source);
        QFETCH(QString, expected);
        const QString once = reindent(language.constData(), source);
        QCOMPARE(once, expected);
        QCOMPARE(reindent(language.constData(), once), once);
        QCOMPARE(flattened(once), flattened(source));
    }

    void refuser_data()
    {
        QTest::addColumn<QByteArray>("language");
        QTest::addColumn<QString>("source");
        QTest::newRow("texte") << QByteArray() << text("  a\n");
        for (const char *l : {"makefile", "markdown", "ini", "toml", "sql"})
            QTest::newRow(l) << QByteArray(l) << text("  a\n");
        QTest::newRow("python, retour inconnu") << QByteArray("python") << text("if a:\n    b\n  c\n");
        QTest::newRow("python, mélange") << QByteArray("python") << text("if a:\n\tb\n        c\n");
        QTest::newRow("yaml, retour inconnu") << QByteArray("yaml") << text("a:\n    b: 1\n  c: 2\n");
        QTest::newRow("yaml, tabulation") << QByteArray("yaml") << text("a:\n\tb: 1\n");
        QTest::newRow("bash, fi manquant") << QByteArray("bash") << text("if a; then\nb\n");
        QTest::newRow("cmake, endif manquant") << QByteArray("cmake") << text("if(A)\nb()\n");
        QTest::newRow("xml, balises croisées") << QByteArray("xml") << text("<a>\n<b>\n</a>\n</b>\n");
    }

    void refuser()
    {
        QFETCH(QByteArray, language);
        QFETCH(QString, source);
        QCOMPARE(reindent(language.constData(), source), QStringLiteral("refus"));
    }

    void codeIncomplet_data()
    {
        QTest::addColumn<QByteArray>("language");
        for (const char *l : {"c", "cpp", "java", "javascript", "json", "css", "bash", "cmake", "html", "xml",
                              "python", "yaml", "ansible"})
            QTest::newRow(l) << QByteArray(l);
    }

    // Texte vide, fermetures en trop, ouvertures jamais fermées : pas de plantage.
    void codeIncomplet()
    {
        QFETCH(QByteArray, language);
        for (const char *s : {"", "\n", "}", ")]}\n}}\n", "({[\n", "\"a\n", "</a>\n", "<", "<a", "- ", "-\n- -", "/*\n",
                              "#", "`\n", "case x in\n", "a: |", "é: {\n"})
            reindent(language.constData(), text(s));
    }
};

QTEST_MAIN(TestReindenter)
#include "tst_reindenter.moc"
