// Tests de LintTool (choix, arguments, sorties réelles de ruff et de shellcheck) et de
// LintController avec de faux linters (scripts) ; les vrais, s'ils sont installés.

#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"
#include "editor/EditorTabs.h"
#include "lint/LintController.h"
#include "lint/LintTool.h"
#include "ui/LintIndicator.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

using Severity = LintProblem::Severity;

namespace {

void writeFile(const QString &path, const QByteArray &data, bool executable = false)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
    if (executable)
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

} // namespace

class TestLint : public QObject
{
    Q_OBJECT

private:
    QByteArray m_path;

private Q_SLOTS:
    void init() { m_path = qgetenv("PATH"); }
    void cleanup() { qputenv("PATH", m_path); }

    void choixDuLinter()
    {
        const QString py = QStringLiteral("python");
        const QString sh = QStringLiteral("bash");
        QCOMPARE(LintTool::forText(py, {}, {}), LintTool::Id::Ruff);
        QCOMPARE(LintTool::forText(sh, QStringLiteral("/a.sh"), {}), LintTool::Id::ShellCheck);
        QVERIFY(!LintTool::forText(sh, QStringLiteral("/a.zsh"), {}));
        // Extension en majuscules : LexerFactory la reconnaît, LintTool aussi.
        QVERIFY(!LintTool::forText(sh, QStringLiteral("/script.ZSH"), {}));
        QVERIFY(!LintTool::forText(sh, QStringLiteral("/.ZSHRC"), {}));
        QVERIFY(!LintTool::forText(sh, QStringLiteral("/a"), QStringLiteral("#!/bin/zsh")));
        QVERIFY(!LintTool::forText(QStringLiteral("java"), {}, {}));
    }

    void argumentsSansConfigurationDangereuse()
    {
        const QStringList shell = LintTool::arguments(LintTool::Id::ShellCheck, QStringLiteral("/p/a.sh"), {});
        QVERIFY(shell.contains(QStringLiteral("--norc")));
        QVERIFY(shell.contains(QStringLiteral("--shell=bash")));
        QVERIFY(LintTool::arguments(LintTool::Id::ShellCheck, QStringLiteral("/p/x.ksh"), {}).contains(QStringLiteral("--shell=ksh")));
        QVERIFY(LintTool::arguments(LintTool::Id::ShellCheck, QStringLiteral("/p/x.KSH"), {}).contains(QStringLiteral("--shell=ksh")));
        QVERIFY(!LintTool::arguments(LintTool::Id::ShellCheck, {}, QStringLiteral("#!/bin/sh")).join(' ').contains("--shell"));
        const QStringList ruff = LintTool::arguments(LintTool::Id::Ruff, QStringLiteral("/p/-a.py"), {});
        QVERIFY(ruff.contains(QStringLiteral("--no-fix")));
        QVERIFY(ruff.contains(QStringLiteral("--no-cache")));
        QVERIFY(ruff.contains(QStringLiteral("--stdin-filename=/p/-a.py")));
    }

    void lectureDesSorties()
    {
        const auto ruff = LintTool::parse(LintTool::Id::Ruff, R"([
            {"code":"F821","location":{"column":11,"row":2},"end_location":{"column":14,"row":2},"message":"Undefined name"},
            {"code":"F401","location":{"column":8,"row":1},"end_location":{"column":10,"row":1},"message":"unused"}])");
        QVERIFY(ruff);
        QCOMPARE(ruff->size(), 2);
        QCOMPARE(ruff->at(0), (LintProblem{0, 7, 0, 9, Severity::Warning, QStringLiteral("F401"), QStringLiteral("unused")}));
        QCOMPARE(ruff->at(1).severity, Severity::Error);
        const auto shell = LintTool::parse(LintTool::Id::ShellCheck, R"({"comments":[
            {"line":1,"endLine":1,"column":6,"endColumn":8,"level":"info","code":2086,"message":"Double quote"}]})");
        QVERIFY(shell);
        QCOMPARE(shell->at(0), (LintProblem{0, 5, 0, 7, Severity::Info, QStringLiteral("SC2086"), QStringLiteral("Double quote")}));
        QVERIFY(LintTool::parse(LintTool::Id::Ruff, "[]")->isEmpty());
        QVERIFY(!LintTool::parse(LintTool::Id::Ruff, "ruff failed"));
        QVERIFY(!LintTool::parse(LintTool::Id::ShellCheck, {}));
    }

    void problemesDansLEditeur()
    {
        EditorTab e;
        e.setText(QStringLiteral("é = nom\n\nfin\n"));
        e.setProblems({{0, 4, 0, 7, Severity::Error, QStringLiteral("F821"), QStringLiteral("inconnu")},
                       {2, 3, 2, 3, Severity::Warning, QStringLiteral("W"), QStringLiteral("bout")},
                       {90, 0, 91, 5, Severity::Warning, {}, QStringLiteral("dehors")}});
        // Colonnes en caractères : « é » fait deux octets.
        QCOMPARE(e.problems().at(0).start, 5);
        QCOMPARE(e.problems().at(0).end, 8);
        QCOMPARE(e.problemTextAt(6), QStringLiteral("F821 : inconnu"));
        QVERIFY(e.problemTextAt(0).isEmpty());
        QCOMPARE(e.problems().at(1).end - e.problems().at(1).start, 1);   // étendue vide : visible
        int line = 0, column = 0;
        e.goTo(0);
        QCOMPARE(e.goToProblem(1)->code, QStringLiteral("F821"));
        e.getCursorPosition(&line, &column);
        QCOMPARE(column, 4);
        QCOMPARE(e.goToProblem(1)->code, QStringLiteral("W"));
        QCOMPARE(e.goToProblem(-1)->code, QStringLiteral("F821"));
        // Colonnes au-delà de la ligne, ligne au-delà du texte : ramenées à la fin.
        EditorTab borders;
        borders.setText(QStringLiteral("é\n\nab"));   // octets : 0-2, 3, 4-6
        borders.setProblems({{0, 50, 0, 50, Severity::Info, {}, {}}, {1, 0, 1, 0, Severity::Info, {}, {}},
                             {0, 0, 2, 99, Severity::Info, {}, {}}, {9, 0, 9, 1, Severity::Info, {}, {}}});
        const auto at = [&borders](int i) { return std::pair(borders.problems().at(i).start, borders.problems().at(i).end); };
        QCOMPARE(at(0), std::pair(0L, 2L));
        QCOMPARE(at(1), std::pair(3L, 4L));   // ligne vide : son saut de ligne
        QCOMPARE(at(2), std::pair(0L, 6L));
        QCOMPARE(at(3), std::pair(5L, 6L));
        e.setProblems({});
        QVERIFY(e.problemTextAt(6).isEmpty());
        QVERIFY(!e.goToProblem(1));
    }

    void analyseDeLOngletCourant()
    {
        QTemporaryDir tmp;
        // Faux ruff : signale un problème si le texte contient « nom ».
        writeFile(tmp.filePath("ruff"), "#!/bin/sh\nif /bin/grep -q nom; then echo '[{\"code\":\"F821\",\"location\":{\"row\":1,\"column\":1},"
                                        "\"end_location\":{\"row\":1,\"column\":4},\"message\":\"x\"}]'; exit 1; else echo '[]'; fi\n", true);
        qputenv("PATH", tmp.path().toUtf8());
        EditorTabs tabs;
        EditorColumns columns{&tabs};
        LintController linter(&columns);
        LintIndicator indicator;
        connect(&linter, &LintController::updated, &indicator,
                [&] { indicator.show(linter.toolName(), linter.error(), tabs.currentEditor()); });
        const QString path = tmp.filePath("a.py");
        writeFile(path, "nom\n");
        EditorTab *e = tabs.openFile(path);
        QCOMPARE(linter.toolName(), QStringLiteral("ruff"));
        QTRY_COMPARE(e->problems().size(), 1);
        QTRY_COMPARE(indicator.text(), QStringLiteral("✕ 1"));
        QVERIFY(!e->isModified());
        e->setText(QStringLiteral("x = 1\n"));
        QTRY_COMPARE(e->problems().size(), 0);
        QTRY_COMPARE(indicator.text(), QStringLiteral("✓ ruff"));
        // Texte brut : rien.
        e->setText(QStringLiteral("nom\n"));
        QTRY_COMPARE(e->problems().size(), 1);
        e->forceLanguage({});
        QTRY_COMPARE(e->problems().size(), 0);
        QVERIFY(linter.toolName().isEmpty());
        e->clearForcedLanguage();
        QTRY_COMPARE(e->problems().size(), 1);
        linter.setEnabled(false);
        QCOMPARE(e->problems().size(), 0);
    }

    // Les deux colonnes sont analysées, chacune avec son échec éventuel.
    void deuxColonnes()
    {
        QTemporaryDir tmp;
        writeFile(tmp.filePath("ruff"), "#!/bin/sh\nt=$(/bin/cat)\ncase \"$t\" in *panne*) echo rate >&2; exit 2;; *nom*) "
                                        "echo '[{\"code\":\"F821\",\"location\":{\"row\":1,\"column\":1},"
                                        "\"end_location\":{\"row\":1,\"column\":4},\"message\":\"x\"}]'; exit 1;; *) echo '[]';; esac\n", true);
        qputenv("PATH", tmp.path().toUtf8());
        writeFile(tmp.filePath("a.py"), "nom\n");
        writeFile(tmp.filePath("b.py"), "nom\n");
        QSplitter splitter;
        EditorColumns columns(&splitter);
        LintController linter(&columns);
        EditorTab *a = columns.openFile(tmp.filePath("a.py"));
        EditorTab *b = columns.openBeside(tmp.filePath("b.py"));
        QTRY_COMPARE(a->problems().size(), 1);
        QTRY_COMPARE(b->problems().size(), 1);
        // Colonne inactive modifiée (remplacement dans le projet, disque).
        a->setText(QStringLiteral("x = 1\n"));
        QTRY_COMPARE(a->problems().size(), 0);
        a->setText(QStringLiteral("panne\n"));
        QTest::qWait(LintController::TypingDelay + 300);
        QVERIFY(linter.error().isEmpty());
        columns.show(a);
        QTRY_COMPARE(linter.error(), QStringLiteral("rate"));
        // Déplacé : toujours suivi.
        columns.openFile(tmp.filePath("a.py"));
        columns.openBeside(tmp.filePath("b.py"));
        QVERIFY(!columns.right());
        b->setText(QStringLiteral("x = 1\n"));
        QTRY_COMPARE(b->problems().size(), 0);
    }

    void linterAbsentOuEnEchec()
    {
        QTemporaryDir tmp;
        qputenv("PATH", tmp.path().toUtf8());
        qputenv("HOME", tmp.path().toUtf8());
        const QString path = tmp.filePath("a.py");
        writeFile(path, "nom\n");
        // Un programme du projet n'est jamais lancé.
        writeFile(tmp.filePath("temoin"), {});
        EditorTabs tabs;
        EditorColumns columns{&tabs};
        LintController linter(&columns);
        tabs.openFile(path);
        QTest::qWait(100);
        QVERIFY(linter.toolName().isEmpty());
        QVERIFY(linter.error().isEmpty());
        writeFile(tmp.filePath("ruff"), "#!/bin/sh\necho 'config <b>illisible</b>' >&2\nexit 2\n", true);
        tabs.currentEditor()->setText(QStringLiteral("x\n"));
        QTRY_VERIFY(linter.error().contains(QStringLiteral("illisible")));
        QVERIFY(tabs.currentEditor()->problems().isEmpty());
    }

    // Analyse trop longue : abandonnée, et les anciens soulignés effacés.
    void depassementDeDuree()
    {
        QTemporaryDir tmp;
        writeFile(tmp.filePath("ruff"), "#!/bin/sh\nt=$(/bin/cat)\ncase \"$t\" in *lent*) exec /bin/sleep 30;; *) "
                                        "echo '[{\"code\":\"F821\",\"location\":{\"row\":1,\"column\":1},"
                                        "\"end_location\":{\"row\":1,\"column\":4},\"message\":\"x\"}]'; exit 1;; esac\n", true);
        qputenv("PATH", tmp.path().toUtf8());
        writeFile(tmp.filePath("a.py"), "nom\n");
        EditorTabs tabs;
        EditorColumns columns{&tabs};
        LintController linter(&columns);
        // Délai de 15 s raccourci : c'est le minuteur enfant réglé sur Timeout.
        QTimer *timeout = nullptr;
        for (QTimer *t : linter.findChildren<QTimer *>(Qt::FindDirectChildrenOnly)) {
            if (t->interval() == LintController::Timeout)
                timeout = t;
        }
        QVERIFY(timeout);
        timeout->setInterval(300);
        EditorTab *e = tabs.openFile(tmp.filePath("a.py"));
        QTRY_COMPARE(e->problems().size(), 1);
        e->setText(QStringLiteral("lent\n"));
        QTRY_VERIFY(!linter.error().isEmpty());
        QVERIFY(e->problems().isEmpty());
    }

    // Fichier déplacé : analysé de nouveau, depuis son nouveau dossier (sa configuration).
    void fichierDeplace()
    {
        QTemporaryDir tmp;
        // Faux ruff : un problème, sauf si le dossier de travail contient « propre ».
        writeFile(tmp.filePath("ruff"), "#!/bin/sh\n/bin/cat >/dev/null\nif [ -e propre ]; then echo '[]'; else "
                                        "echo '[{\"code\":\"F821\",\"location\":{\"row\":1,\"column\":1},"
                                        "\"end_location\":{\"row\":1,\"column\":4},\"message\":\"x\"}]'; exit 1; fi\n", true);
        qputenv("PATH", tmp.path().toUtf8());
        QVERIFY(QDir(tmp.path()).mkdir("a"));
        QVERIFY(QDir(tmp.path()).mkdir("b"));
        writeFile(tmp.filePath("a/x.py"), "nom\n");
        writeFile(tmp.filePath("b/propre"), {});
        EditorTabs tabs;
        EditorColumns columns{&tabs};
        LintController linter(&columns);
        EditorTab *e = tabs.openFile(tmp.filePath("a/x.py"));
        QTRY_COMPARE(e->problems().size(), 1);
        QVERIFY(QFile::rename(tmp.filePath("a/x.py"), tmp.filePath("b/x.py")));
        e->relocate(tmp.filePath("b/x.py"));
        QTRY_COMPARE(e->problems().size(), 0);
    }

    void vraisLinters()
    {
        QTemporaryDir tmp;
        EditorTabs tabs;
        EditorColumns columns{&tabs};
        LintController linter(&columns);
        if (LintTool::executable(LintTool::Id::Ruff).isEmpty() || LintTool::executable(LintTool::Id::ShellCheck).isEmpty())
            QSKIP("ruff ou shellcheck absent");
        writeFile(tmp.filePath("a.py"), "import os\nx = \"é\" + nom\n");
        EditorTab *py = tabs.openFile(tmp.filePath("a.py"));
        QTRY_VERIFY(py->problems().size() >= 2);
        QVERIFY(py->problemTextAt(py->text().toUtf8().indexOf("nom")).contains(QStringLiteral("F821")));
        writeFile(tmp.filePath("a.sh"), "echo é $1\n");
        EditorTab *sh = tabs.openFile(tmp.filePath("a.sh"));
        QTRY_COMPARE(sh->problems().size(), 1);
        QVERIFY(sh->problemTextAt(sh->text().toUtf8().indexOf("$1")).contains(QStringLiteral("SC2086")));
        // Configuration piégée du projet : mémoire bornée, échec signalé, éditeur vivant.
        writeFile(tmp.filePath("ruff.toml"), "extend = \"/dev/zero\"\n");
        tabs.setCurrentWidget(py);
        py->append(QStringLiteral("y = 1\n"));
        QTRY_VERIFY_WITH_TIMEOUT(!linter.error().isEmpty(), 20000);
    }
};

QTEST_MAIN(TestLint)
#include "tst_lint.moc"
