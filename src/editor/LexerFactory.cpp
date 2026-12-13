#include "editor/LexerFactory.h"

#include <Qsci/qscilexerbash.h>
#include <Qsci/qscilexercmake.h>
#include <Qsci/qscilexercpp.h>
#include <Qsci/qscilexercss.h>
#include <Qsci/qscilexerhtml.h>
#include <Qsci/qscilexerjava.h>
#include <Qsci/qscilexerjavascript.h>
#include <Qsci/qscilexerjson.h>
#include <Qsci/qscilexermakefile.h>
#include <Qsci/qscilexermarkdown.h>
#include <Qsci/qscilexerproperties.h>
#include <Qsci/qscilexerpython.h>
#include <Qsci/qscilexersql.h>
#include <Qsci/qscilexerxml.h>
#include <Qsci/qscilexeryaml.h>

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>

#include <vector>

namespace {

const std::vector<LexerFactory::Language> &languages()
{
    using S = QString;
    static const std::vector<LexerFactory::Language> list = {
        {S("ansible"), S("Ansible"), S("#"), {}, {}},
        {S("bash"), S("Bash"), S("#"), {}, {}},
        {S("c"), S("C"), S("//"), S("/*"), S("*/")},
        {S("cmake"), S("CMake"), S("#"), {}, {}},
        {S("cpp"), S("C++"), S("//"), S("/*"), S("*/")},
        {S("css"), S("CSS"), {}, S("/*"), S("*/")},
        {S("html"), S("HTML"), {}, S("<!--"), S("-->")},
        {S("ini"), S("INI"), S(";"), {}, {}},
        {S("java"), S("Java"), S("//"), S("/*"), S("*/")},
        {S("javascript"), S("JavaScript"), S("//"), S("/*"), S("*/")},
        {S("json"), S("JSON"), {}, {}, {}},
        {S("makefile"), S("Makefile"), S("#"), {}, {}},
        {S("markdown"), S("Markdown"), {}, S("<!--"), S("-->")},
        {S("python"), S("Python"), S("#"), {}, {}},
        {S("sql"), S("SQL"), S("--"), S("/*"), S("*/")},
        {S("toml"), S("TOML"), S("#"), {}, {}},
        {S("xml"), S("XML"), {}, S("<!--"), S("-->")},
        {S("yaml"), S("YAML"), S("#"), {}, {}},
    };
    return list;
}

// Extension (en minuscules) → langage.
const QHash<QString, QString> &extensions()
{
    static const QHash<QString, QString> map = [] {
        QHash<QString, QString> m;
        auto add = [&m](const char *lang, std::initializer_list<const char *> exts) {
            for (const char *e : exts)
                m.insert(QLatin1String(e), QLatin1String(lang));
        };
        add("bash", {"sh", "bash", "zsh", "ksh"});
        add("c", {"c"});
        add("cmake", {"cmake"});
        add("cpp", {"cpp", "cc", "cxx", "c++", "h", "hh", "hpp", "hxx", "h++", "ino"});
        add("css", {"css"});
        add("html", {"html", "htm", "xhtml"});
        add("ini", {"ini", "cfg", "conf", "desktop", "properties", "service"});
        add("java", {"java"});
        add("javascript", {"js", "mjs", "cjs"});
        add("json", {"json", "jsonc", "geojson"});
        add("markdown", {"md", "markdown", "mkd"});
        add("python", {"py", "pyw", "pyi"});
        add("sql", {"sql"});
        add("toml", {"toml"});
        add("xml", {"xml", "svg", "xsd", "xsl", "ui", "qrc"});
        add("yaml", {"yml", "yaml"});
        return m;
    }();
    return map;
}

// Noms de fichiers complets (sans extension parlante).
QString languageForFileName(const QString &name)
{
    static const QHash<QString, QString> names = {
        {QStringLiteral("CMakeLists.txt"), QStringLiteral("cmake")},
        {QStringLiteral("Makefile"), QStringLiteral("makefile")},
        {QStringLiteral("makefile"), QStringLiteral("makefile")},
        {QStringLiteral("GNUmakefile"), QStringLiteral("makefile")},
        {QStringLiteral(".bashrc"), QStringLiteral("bash")},
        {QStringLiteral(".bash_profile"), QStringLiteral("bash")},
        {QStringLiteral(".bash_aliases"), QStringLiteral("bash")},
        {QStringLiteral(".profile"), QStringLiteral("bash")},
        {QStringLiteral(".zshrc"), QStringLiteral("bash")},
        {QStringLiteral(".editorconfig"), QStringLiteral("ini")},
        {QStringLiteral(".gitconfig"), QStringLiteral("ini")},
    };
    return names.value(name);
}

// « #!/bin/bash », « #!/usr/bin/env python3 -u » → langage de l'interpréteur.
QString languageForShebang(const QString &firstLine)
{
    if (!firstLine.startsWith(QLatin1String("#!")))
        return {};
    static const QRegularExpression re(
        QStringLiteral(R"(^#!\s*(?:\S*/)?(?:env\s+(?:-\S+\s+)*)?(\S+))"));
    const QRegularExpressionMatch m = re.match(firstLine);
    if (!m.hasMatch())
        return {};
    const QString interpreter = m.captured(1).section(QLatin1Char('/'), -1);
    if (interpreter.startsWith(QLatin1String("python")))
        return QStringLiteral("python");
    static const QStringList shells = {QStringLiteral("sh"), QStringLiteral("bash"),
                                       QStringLiteral("zsh"), QStringLiteral("ksh"),
                                       QStringLiteral("dash")};
    if (shells.contains(interpreter))
        return QStringLiteral("bash");
    if (interpreter == QLatin1String("node"))
        return QStringLiteral("javascript");
    if (interpreter.startsWith(QLatin1String("make")))
        return QStringLiteral("makefile");
    return {};
}

// Fichier YAML d'Ansible, reconnu à son chemin : rôle (tasks, handlers, defaults, vars,
// meta), group_vars / host_vars, playbook*.yml, site.yml, ou dossier ansible / playbooks.
bool isAnsiblePath(const QString &path)
{
    static const QRegularExpression re(QStringLiteral(
        R"((^|/)(roles/[^/]+/(tasks|handlers|defaults|vars|meta)|group_vars|host_vars|ansible|playbooks)/)"
        R"(|(^|/)(playbook[^/]*|site)\.ya?ml$)"));
    return re.match(QDir::fromNativeSeparators(path)).hasMatch();
}

} // namespace

QString LexerFactory::languageForFile(const QString &path, const QString &firstLine)
{
    const QFileInfo info(path);
    const QString byName = languageForFileName(info.fileName());
    if (!byName.isEmpty())
        return byName;
    const QString suffix = info.suffix().toLower();
    if (!suffix.isEmpty()) {
        const QString byExt = extensions().value(suffix);
        if (byExt == QLatin1String("yaml") && isAnsiblePath(path))
            return QStringLiteral("ansible");
        if (!byExt.isEmpty())
            return byExt;
    }
    return languageForShebang(firstLine);
}

const LexerFactory::Language *LexerFactory::language(const QString &id)
{
    for (const Language &l : languages()) {
        if (l.id == id)
            return &l;
    }
    return nullptr;
}

QStringList LexerFactory::languageIds()
{
    QStringList ids;
    for (const Language &l : languages())
        ids << l.id;
    return ids;
}

QsciLexer *LexerFactory::createLexer(const QString &id, QObject *parent)
{
    if (id == QLatin1String("bash"))
        return new QsciLexerBash(parent);
    if (id == QLatin1String("c") || id == QLatin1String("cpp"))
        return new QsciLexerCPP(parent);
    if (id == QLatin1String("cmake"))
        return new QsciLexerCMake(parent);
    if (id == QLatin1String("css"))
        return new QsciLexerCSS(parent);
    if (id == QLatin1String("html"))
        return new QsciLexerHTML(parent);
    if (id == QLatin1String("ini") || id == QLatin1String("toml"))
        return new QsciLexerProperties(parent);   // pas de lexer TOML dans QScintilla
    if (id == QLatin1String("java"))
        return new QsciLexerJava(parent);
    if (id == QLatin1String("javascript"))
        return new QsciLexerJavaScript(parent);
    if (id == QLatin1String("json")) {
        auto *lexer = new QsciLexerJSON(parent);
        lexer->setHighlightComments(true);   // config.json et .jsonc sont commentés
        return lexer;
    }
    if (id == QLatin1String("makefile"))
        return new QsciLexerMakefile(parent);
    if (id == QLatin1String("markdown"))
        return new QsciLexerMarkdown(parent);
    if (id == QLatin1String("python"))
        return new QsciLexerPython(parent);
    if (id == QLatin1String("sql"))
        return new QsciLexerSQL(parent);
    if (id == QLatin1String("xml"))
        return new QsciLexerXML(parent);
    if (id == QLatin1String("yaml") || id == QLatin1String("ansible"))
        return new QsciLexerYAML(parent);
    return nullptr;
}
