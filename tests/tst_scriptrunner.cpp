// Tests de ScriptRunner : interpréteur choisi (ligne #!, extension, environnement virtuel),
// chemins entre apostrophes, caractères de contrôle refusés.

#include "terminal/ScriptRunner.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

namespace {

const QString Python = QStringLiteral("python");
const QString Bash = QStringLiteral("bash");

void makePython(const QString &venv)
{
    QVERIFY(QDir().mkpath(venv + QStringLiteral("/bin")));
    QFile f(venv + QStringLiteral("/bin/python"));
    QVERIFY(f.open(QIODevice::WriteOnly));
    QVERIFY(f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
}

} // namespace

class TestScriptRunner : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void interpreteur_data()
    {
        QTest::addColumn<QString>("language");
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("firstLine");
        QTest::addColumn<QString>("expected");

        QTest::newRow("python") << Python << "a.py" << "import os" << "python3";
        QTest::newRow("bash") << Bash << "a.sh" << "echo" << "bash";
        QTest::newRow("zsh") << Bash << "a.zsh" << "echo" << "zsh";
        QTest::newRow("ksh") << Bash << "a.ksh" << "echo" << "ksh";
        QTest::newRow("options") << Bash << "a.sh" << "#!/bin/bash -e -u" << "/bin/bash -e -u";
        QTest::newRow("espace") << Bash << "a" << "#! /bin/sh" << "/bin/sh";
        QTest::newRow("env") << Python << "a" << "#!/usr/bin/env python3.12" << "python3.12";
        QTest::newRow("env -S") << Python << "a" << "#!/usr/bin/env -S A=1 python3 -u" << "python3 -u";
        QTest::newRow("env seul") << Bash << "a" << "#!/usr/bin/env" << "bash";
        QTest::newRow("inconnu") << Bash << "a" << "#!/usr/bin/perl" << "bash";
        QTest::newRow("autre langage") << Python << "a.py" << "#!/bin/bash" << "python3";
        QTest::newRow("injection") << Bash << "a" << "#!/bin/bash ;reboot $(x)" << "/bin/bash ';reboot' '$(x)'";
    }

    void interpreteur()
    {
        QFETCH(QString, language);
        QFETCH(QString, file);
        QFETCH(QString, firstLine);
        QFETCH(QString, expected);
        const QString path = QStringLiteral("/absent/") + file;
        QCOMPARE(ScriptRunner::command(language, path, firstLine, {}).value_or(QString()),
                 QStringLiteral("env -C '/absent' %1 %2").arg(expected, file));
    }

    void environnementVirtuel()
    {
        QTemporaryDir tmp;
        const QString project = tmp.path();
        const QString sub = project + QStringLiteral("/src");
        const QString path = sub + QStringLiteral("/a.py");
        QVERIFY(QDir().mkpath(sub));
        auto uses = [&](const QString &python, const QString &firstLine = {}) {
            return ScriptRunner::command(Python, path, firstLine, project).value_or(QString())
                .contains(QLatin1Char(' ') + python + QLatin1Char(' '));
        };
        QVERIFY(uses(QStringLiteral("python3")));
        makePython(project + QStringLiteral("/venv"));
        QVERIFY(uses(project + QStringLiteral("/venv/bin/python")));
        QVERIFY(uses(project + QStringLiteral("/venv/bin/python"), QStringLiteral("#!/usr/bin/env python3")));
        // Version demandée par le script : respectée.
        QVERIFY(uses(QStringLiteral("python3.12"), QStringLiteral("#!/usr/bin/env python3.12")));
        // Celui du script passe avant celui du projet.
        makePython(sub + QStringLiteral("/.venv"));
        QVERIFY(uses(sub + QStringLiteral("/.venv/bin/python")));
    }

    // env prendrait un programme contenant « = » pour une variable.
    void egalDansLeChemin()
    {
        QTemporaryDir tmp;
        const QString dir = tmp.path() + QStringLiteral("/a=b");
        makePython(dir + QStringLiteral("/.venv"));
        QCOMPARE(ScriptRunner::command(Python, dir + QStringLiteral("/a.py"), {}, {}).value_or(QString()),
                 QStringLiteral("env -C '%1' .venv/bin/python a.py").arg(dir));
    }

    void apostrophes()
    {
        QCOMPARE(ScriptRunner::command(Bash, QStringLiteral("/a b/l'été $(x).sh"), {}, {}).value_or(QString()),
                 QStringLiteral("env -C '/a b' bash 'l'\\''été $(x).sh'"));
        QCOMPARE(ScriptRunner::command(Bash, QStringLiteral("/a/-c.sh"), {}, {}).value_or(QString()),
                 QStringLiteral("env -C '/a' bash ./-c.sh"));
    }

    void refus()
    {
        QVERIFY(ScriptRunner::supports(Python));
        QVERIFY(ScriptRunner::supports(Bash));
        QVERIFY(!ScriptRunner::supports(QStringLiteral("json")));
        QVERIFY(!ScriptRunner::supports({}));
        QVERIFY(!ScriptRunner::command(QStringLiteral("json"), QStringLiteral("/a.json"), {}, {}));
        QVERIFY(!ScriptRunner::command(Bash, {}, {}, {}));
        QVERIFY(!ScriptRunner::command(Bash, QStringLiteral("/a\nreboot\n.sh"), {}, {}));
        QVERIFY(!ScriptRunner::command(Bash, QStringLiteral("/a\x03.sh"), {}, {}));
        QVERIFY(!ScriptRunner::command(Bash, QStringLiteral("/a\x7f.sh"), {}, {}));
        QVERIFY(!ScriptRunner::command(Bash, QStringLiteral("/a.sh"), QStringLiteral("#!/bin/bash -e\x03"), {}));
    }
};

QTEST_GUILESS_MAIN(TestScriptRunner)
#include "tst_scriptrunner.moc"
