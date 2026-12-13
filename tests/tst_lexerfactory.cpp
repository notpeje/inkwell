// Tests de LexerFactory (langage d'un fichier, lexers) et du rangement des styles par Theme.

#include "editor/LexerFactory.h"
#include "editor/Theme.h"

#include <Qsci/qscilexer.h>
#include <Qsci/qscilexerpython.h>

#include <QFont>
#include <QObject>
#include <QTest>


class TestLexerFactory : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void langageParExtension_data()
    {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("language");
        QTest::newRow("python") << "a/b.py" << "python";
        QTest::newRow("majuscules") << "B.PY" << "python";
        QTest::newRow("java") << "Main.java" << "java";
        QTest::newRow("c") << "x.c" << "c";
        QTest::newRow("cpp") << "x.cpp" << "cpp";
        QTest::newRow("en-tête") << "x.h" << "cpp";
        QTest::newRow("hpp") << "x.hpp" << "cpp";
        QTest::newRow("bash") << "run.sh" << "bash";
        QTest::newRow("bashrc") << "/home/u/.bashrc" << "bash";
        QTest::newRow("json") << "package.json" << "json";
        QTest::newRow("yaml") << "ci.yml" << "yaml";
        QTest::newRow("yaml long") << "ci.yaml" << "yaml";
        QTest::newRow("ansible rôle") << "/p/roles/sshd/tasks/main.yml" << "ansible";
        QTest::newRow("ansible handlers") << "roles/x/handlers/main.yaml" << "ansible";
        QTest::newRow("ansible defaults") << "roles/x/defaults/main.yml" << "ansible";
        QTest::newRow("ansible group_vars") << "inventaire/group_vars/all.yml" << "ansible";
        QTest::newRow("ansible host_vars") << "host_vars/web1.yml" << "ansible";
        QTest::newRow("ansible playbook") << "/p/playbook.yml" << "ansible";
        QTest::newRow("ansible playbook nommé") << "playbook-web.yaml" << "ansible";
        QTest::newRow("ansible site") << "site.yml" << "ansible";
        QTest::newRow("ansible dossier") << "/p/ansible/deploy.yml" << "ansible";
        QTest::newRow("yaml dans un rôle") << "roles/x/files/data.yml" << "yaml";
        QTest::newRow("yaml docker") << "/p/roles-docs/docker-compose.yml" << "yaml";
        QTest::newRow("jinja d'un rôle") << "roles/x/tasks/notes.txt" << "";
        QTest::newRow("markdown") << "README.md" << "markdown";
        QTest::newRow("sql") << "schema.sql" << "sql";
        QTest::newRow("html") << "index.html" << "html";
        QTest::newRow("css") << "style.css" << "css";
        QTest::newRow("toml") << "Cargo.toml" << "toml";
        QTest::newRow("ini") << "setup.cfg" << "ini";
        QTest::newRow("cmake") << "CMakeLists.txt" << "cmake";
        QTest::newRow("makefile") << "Makefile" << "makefile";
        QTest::newRow("texte") << "notes.txt" << "";
        QTest::newRow("sans extension") << "LICENSE" << "";
    }

    void langageParExtension()
    {
        QFETCH(QString, path);
        QFETCH(QString, language);
        QCOMPARE(LexerFactory::languageForFile(path), language);
    }

    void langageParShebang_data()
    {
        QTest::addColumn<QString>("firstLine");
        QTest::addColumn<QString>("language");
        QTest::newRow("bash") << "#!/bin/bash" << "bash";
        QTest::newRow("sh") << "#! /bin/sh -e" << "bash";
        QTest::newRow("env python") << "#!/usr/bin/env python3" << "python";
        QTest::newRow("env -S") << "#!/usr/bin/env -S python3 -u" << "python";
        QTest::newRow("node") << "#!/usr/bin/env node" << "javascript";
        QTest::newRow("inconnu") << "#!/usr/bin/perl" << "";
        QTest::newRow("pas de shebang") << "# bash" << "";
    }

    void langageParShebang()
    {
        QFETCH(QString, firstLine);
        QFETCH(QString, language);
        QCOMPARE(LexerFactory::languageForFile(QStringLiteral("bin/outil"), firstLine), language);
    }

    void lExtensionPasseAvantLeShebang()
    {
        QCOMPARE(LexerFactory::languageForFile(QStringLiteral("a.py"), QStringLiteral("#!/bin/sh")),
                 QStringLiteral("python"));
    }

    void chaqueLangageASonLexerEtSesCommentaires()
    {
        const QStringList ids = LexerFactory::languageIds();
        QVERIFY(ids.size() >= 13);
        for (const QString &id : ids) {
            const LexerFactory::Language *lang = LexerFactory::language(id);
            QVERIFY(lang);
            QCOMPARE(lang->id, id);
            QVERIFY(!lang->name.isEmpty());
            // Commentaire de bloc : début et fin vont ensemble.
            QCOMPARE(lang->blockStart.isEmpty(), lang->blockEnd.isEmpty());
            QObject parent;
            QVERIFY2(LexerFactory::createLexer(id, &parent), qPrintable(id));
        }
        QCOMPARE(LexerFactory::language(QStringLiteral("python"))->lineComment, QStringLiteral("#"));
        QCOMPARE(LexerFactory::language(QStringLiteral("cpp"))->lineComment, QStringLiteral("//"));
        QCOMPARE(LexerFactory::language(QStringLiteral("sql"))->lineComment, QStringLiteral("--"));
        QCOMPARE(LexerFactory::language(QStringLiteral("html"))->blockStart, QStringLiteral("<!--"));
        QVERIFY(LexerFactory::language(QStringLiteral("json"))->lineComment.isEmpty());
        QVERIFY(!LexerFactory::language(QStringLiteral("inconnu")));
    }

    void identifiantInconnuSansLexer()
    {
        QObject parent;
        QVERIFY(!LexerFactory::createLexer(QString(), &parent));
        QVERIFY(!LexerFactory::createLexer(QStringLiteral("cobol"), &parent));
        QVERIFY(parent.children().isEmpty());
    }

    void rolesDesStyles_data()
    {
        QTest::addColumn<QString>("description");
        QTest::addColumn<int>("role");
        QTest::newRow("commentaire") << "Comment" << int(Theme::Role::Comment);
        QTest::newRow("doc") << "JavaDoc style comment keyword" << int(Theme::Role::Comment);
        QTest::newRow("inactif") << "Inactive keyword" << int(Theme::Role::Comment);
        QTest::newRow("mot-clé") << "Keyword" << int(Theme::Role::Keyword);
        QTest::newRow("chaîne") << "Double-quoted string" << int(Theme::Role::String);
        QTest::newRow("non fermée") << "Unclosed string" << int(Theme::Role::String);
        QTest::newRow("nombre") << "Number" << int(Theme::Role::Number);
        QTest::newRow("opérateur") << "Operator" << int(Theme::Role::Operator);
        QTest::newRow("préprocesseur") << "Pre-processor block" << int(Theme::Role::Preprocessor);
        QTest::newRow("décorateur") << "Decorator" << int(Theme::Role::Preprocessor);
        QTest::newRow("classe") << "Class name" << int(Theme::Role::Definition);
        QTest::newRow("propriété") << "Property" << int(Theme::Role::Definition);
        QTest::newRow("erreur") << "Parsing error" << int(Theme::Role::Error);
        QTest::newRow("défaut") << "Default" << int(Theme::Role::Default);
        QTest::newRow("identifiant") << "Identifier" << int(Theme::Role::Default);
    }

    void rolesDesStyles()
    {
        QFETCH(QString, description);
        QFETCH(int, role);
        QCOMPARE(int(Theme::roleForStyle(description)), role);
    }

    void themeAppliqueAuLexer()
    {
        const Theme theme = Theme::dark();
        QsciLexerPython lexer;
        theme.applyToLexer(&lexer, QFont(QStringLiteral("Monospace"), 13));
        QCOMPARE(lexer.color(QsciLexerPython::Comment), theme.comment);
        QCOMPARE(lexer.color(QsciLexerPython::Keyword), theme.keyword);
        QCOMPARE(lexer.color(QsciLexerPython::DoubleQuotedString), theme.string);
        QCOMPARE(lexer.color(QsciLexerPython::Default), theme.foreground);
        QCOMPARE(lexer.paper(QsciLexerPython::Comment), theme.background);
        QCOMPARE(lexer.font(QsciLexerPython::Keyword).pointSize(), 13);
    }

    void nomsDeThemes()
    {
        QCOMPARE(Theme::byName(QStringLiteral("light")).name, QStringLiteral("light"));
        QCOMPARE(Theme::byName(QStringLiteral("dark")).name, QStringLiteral("dark"));
        QCOMPARE(Theme::byName(QStringLiteral("?")).name, QStringLiteral("dracula"));   // nom inconnu : thème par défaut
        QVERIFY(Theme::dark().isDark);
        QVERIFY(!Theme::light().isDark);
    }
};

QTEST_MAIN(TestLexerFactory)
#include "tst_lexerfactory.moc"
