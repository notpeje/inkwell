// Tests d'EditorTab : chargement, enregistrement, état modifié.

#include "editor/EditorTab.h"

#include <Qsci/qscilexer.h>

#include <QAccessible>
#include <QAction>
#include <QFile>
#include <QMenu>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <sys/stat.h>

namespace {

void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

QByteArray readFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

} // namespace

class TestEditorTab : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void chargeUnFichierExistant()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("é.txt"));
        writeFile(path, "bonjour\nété\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QCOMPARE(tab.text(), QStringLiteral("bonjour\nété\n"));
        QVERIFY(!tab.isModified());
        QVERIFY(!tab.isUntitled());
        QCOMPARE(tab.filePath(), EditorTab::normalizedPath(path));
        QCOMPARE(tab.displayName(), QStringLiteral("é.txt"));
        QCOMPARE(tab.eolMode(), QsciScintilla::EolUnix);
    }

    void fichierAbsentDonneUnEditeurVide()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("nouveau.py"));
        EditorTab tab;
        QVERIFY(tab.load(path));
        QVERIFY(tab.text().isEmpty());
        QVERIFY(!tab.isModified());
        QCOMPARE(tab.filePath(), EditorTab::normalizedPath(path));
        // Créé au premier enregistrement.
        tab.setText(QStringLiteral("x = 1\n"));
        QVERIFY(tab.save());
        QCOMPARE(readFile(path), QByteArray("x = 1\n"));
    }

    void fichierIllisibleEchoueSansRienChanger()
    {
        QTemporaryDir tmp;
        EditorTab tab;
        QString error;
        // Un dossier ne s'ouvre pas comme un fichier.
        QVERIFY(!tab.load(tmp.path(), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(tab.isUntitled());
    }

    void fichierSpecialRefuse()
    {
        // Projet piégé : un tube nommé bloquerait l'ouverture, un lien vers /dev/zero se
        // lirait jusqu'à épuiser la mémoire. Les deux sont refusés tout de suite.
        QTemporaryDir tmp;
        const QString fifo = tmp.filePath(QStringLiteral("tube"));
        QCOMPARE(::mkfifo(QFile::encodeName(fifo).constData(), 0600), 0);
        const QString zero = tmp.filePath(QStringLiteral("zero"));
        QVERIFY(QFile::link(QStringLiteral("/dev/zero"), zero));
        for (const QString &path : {fifo, zero}) {
            EditorTab tab;
            QString error;
            QVERIFY(!tab.load(path, &error));
            QVERIFY(!error.isEmpty());
            QVERIFY(tab.isUntitled());
        }
    }

    void modificationPuisEnregistrement()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("a.txt"));
        writeFile(path, "a\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QSignalSpy spy(&tab, &QsciScintilla::modificationChanged);

        tab.append(QStringLiteral("b\n"));
        QVERIFY(tab.isModified());
        QCOMPARE(spy.count(), 1);

        QVERIFY(tab.save());
        QVERIFY(!tab.isModified());
        QCOMPARE(spy.count(), 2);
        QCOMPARE(readFile(path), QByteArray("a\nb\n"));
    }

    void annulerRevientALEtatNonModifie()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("a.txt"));
        writeFile(path, "a\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QVERIFY(!tab.isUndoAvailable());   // le chargement lui-même ne s'annule pas
        // Frappe réelle (append() de QScintilla vide l'historique d'annulation).
        QTest::keyClicks(&tab, QStringLiteral("b"));
        QVERIFY(tab.isModified());
        tab.undo();
        QVERIFY(!tab.isModified());
        QCOMPARE(tab.text(), QStringLiteral("a\n"));
    }

    void sansTitreNePeutPasEnregistrerSansNom()
    {
        EditorTab tab;
        QVERIFY(tab.isUntitled());
        QCOMPARE(tab.displayName(), QStringLiteral("sans titre"));
        tab.setText(QStringLiteral("x"));
        QString error;
        QVERIFY(!tab.save(&error));
        QVERIFY(!error.isEmpty());
        QVERIFY(tab.isModified());
    }

    void enregistrerSousChangeLeChemin()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("b.md"));
        EditorTab tab;
        QSignalSpy spy(&tab, &EditorTab::filePathChanged);
        tab.setText(QStringLiteral("# titre\n"));
        QVERIFY(tab.saveAs(path));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(tab.filePath(), EditorTab::normalizedPath(path));
        QCOMPARE(tab.displayName(), QStringLiteral("b.md"));
        QVERIFY(!tab.isModified());
        QCOMPARE(readFile(path), QByteArray("# titre\n"));
    }

    void echecDEnregistrementGardeLEtatModifie()
    {
        QTemporaryDir tmp;
        EditorTab tab;
        tab.setText(QStringLiteral("x"));
        QString error;
        QVERIFY(!tab.saveAs(tmp.filePath(QStringLiteral("absent/f.txt")), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(tab.isModified());
        QVERIFY(tab.isUntitled());
    }

    void finsDeLigneWindowsConservees()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("w.txt"));
        writeFile(path, "a\r\nb\r\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QCOMPARE(tab.eolMode(), QsciScintilla::EolWindows);
        QVERIFY(tab.save());
        QCOMPARE(readFile(path), QByteArray("a\r\nb\r\n"));
    }

    void lexerChoisiDApresLExtension()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("a.py"));
        writeFile(path, "x = 1\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QCOMPARE(tab.language(), QStringLiteral("python"));
        QVERIFY(tab.lexer());
        QCOMPARE(QString::fromLatin1(tab.lexer()->language()), QStringLiteral("Python"));
    }

    void lexerChoisiDApresLeShebang()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("outil"));
        writeFile(path, "#!/usr/bin/env bash\necho ok\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QCOMPARE(tab.language(), QStringLiteral("bash"));
    }

    void texteBrutSansLexer()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("notes.txt"));
        writeFile(path, "rien\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QVERIFY(tab.language().isEmpty());
        QVERIFY(!tab.lexer());
        // Le fond du texte brut suit le thème.
        const Theme theme = Theme::dark();
        const long back = tab.SendScintilla(QsciScintillaBase::SCI_STYLEGETBACK, 0UL);
        QCOMPARE(back, long(theme.background.red() | theme.background.green() << 8
                            | theme.background.blue() << 16));
    }

    void enregistrerSousChangeLeLexer()
    {
        QTemporaryDir tmp;
        EditorTab tab;
        tab.setText(QStringLiteral("SELECT 1;\n"));
        QVERIFY(!tab.lexer());
        QVERIFY(tab.saveAs(tmp.filePath(QStringLiteral("q.sql"))));
        QCOMPARE(tab.language(), QStringLiteral("sql"));
        QsciLexer *sql = tab.lexer();
        QVERIFY(sql);
        QVERIFY(tab.saveAs(tmp.filePath(QStringLiteral("q.txt"))));
        QVERIFY(!tab.lexer());
        QVERIFY(tab.language().isEmpty());
    }

    void reglagesAppliques()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("a.cpp"));
        writeFile(path, "int main() { return 0; }\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QVERIFY(tab.marginWidth(0) > 0);   // numéros de ligne par défaut
        QVERIFY(tab.folding() != QsciScintilla::NoFoldStyle);

        EditorSettings s;
        s.tabWidth = 2;
        s.softTabs = false;
        s.showLineNumbers = false;
        s.folding = false;
        s.highlightCurrentLine = false;
        s.fontSize = 17;
        const Theme light = Theme::light();
        tab.applySettings(s, light);
        QCOMPARE(tab.tabWidth(), 2);
        QVERIFY(tab.indentationsUseTabs());
        QCOMPARE(tab.marginWidth(0), 0);
        QCOMPARE(tab.folding(), QsciScintilla::NoFoldStyle);
        QVERIFY(tab.lexer());   // le lexer est gardé
        QCOMPARE(tab.lexer()->paper(0), light.background);
        QCOMPARE(tab.lexer()->font(0).pointSize(), 17);
        QVERIFY(!tab.isModified());
    }

    void largeurDesNumerosSuitLeNombreDeLignes()
    {
        EditorTab tab;
        const int small = tab.marginWidth(0);
        QVERIFY(small > 0);
        tab.setText(QString(20000, QLatin1Char('\n')));
        QVERIFY(tab.marginWidth(0) > small);
    }

    void signalSavedEmis()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("s.txt"));
        EditorTab tab;
        QVERIFY(tab.load(path));
        QSignalSpy spy(&tab, &EditorTab::saved);
        tab.setText(QStringLiteral("x"));
        QVERIFY(tab.save());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), EditorTab::normalizedPath(path));
    }

    void conversionDesFinsDeLigneAnnulable()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("w.txt"));
        writeFile(path, "a\r\nb\r\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QCOMPARE(tab.eolMode(), QsciScintilla::EolWindows);
        QSignalSpy spy(&tab, &EditorTab::eolModeChanged);
        tab.setLineEndings(QsciScintilla::EolUnix);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(tab.eolMode(), QsciScintilla::EolUnix);
        QCOMPARE(tab.text(), QStringLiteral("a\nb\n"));
        QVERIFY(tab.save());
        QCOMPARE(readFile(path), QByteArray("a\nb\n"));
        // Un seul ctrl-z rend tout le texte d'avant.
        tab.undo();
        QCOMPARE(tab.text(), QStringLiteral("a\r\nb\r\n"));
        tab.redo();
        tab.setLineEndings(QsciScintilla::EolWindows);
        QCOMPARE(tab.text(), QStringLiteral("a\r\nb\r\n"));
    }

    void latin1LuEtEnregistreTelQuel()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("latin1.txt"));
        writeFile(path, "caf\xe9\n");
        EditorTab tab;
        QSignalSpy spy(&tab, &EditorTab::encodingChanged);
        QVERIFY(tab.load(path));
        QCOMPARE(tab.text(), QStringLiteral("café\n"));
        QCOMPARE(tab.encoding(), TextEncoding::Id::Latin1);
        QVERIFY(!tab.hasInvalidUtf8());
        QCOMPARE(spy.count(), 1);
        tab.insertAt(QStringLiteral("d\u00e9j\u00e0 "), 0, 0);
        QVERIFY(tab.save());
        QCOMPARE(readFile(path), QByteArray("d\xe9j\xe0 caf\xe9\n"));

        // Caractère absent de Latin-1 : refusé avec un message, fichier intact.
        tab.insertAt(QStringLiteral("€"), 0, 0);
        QString error;
        QVERIFY(!tab.save(&error));
        QVERIFY(error.contains(QStringLiteral("€")));
        QCOMPARE(readFile(path), QByteArray("d\xe9j\xe0 caf\xe9\n"));
        tab.setEncoding(TextEncoding::Id::Windows1252);
        QVERIFY(tab.save());
        QCOMPARE(readFile(path), QByteArray("\x80" "d\xe9j\xe0 caf\xe9\n"));
        tab.setEncoding(TextEncoding::Id::Utf8);
        QVERIFY(tab.save());
        QCOMPARE(readFile(path), QStringLiteral("€déjà café\n").toUtf8());
        QVERIFY(tab.reload());
        QCOMPARE(tab.encoding(), TextEncoding::Id::Utf8);
    }

    void utf8InvalideJamaisEcrase()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("binaire.bin"));
        const QByteArray original("caf\xe9\0\n", 6);
        writeFile(path, original);
        EditorTab tab;
        QVERIFY(tab.load(path));
        tab.insertAt(QStringLiteral("x"), 0, 0);
        QString error;
        QVERIFY(!tab.save(&error));
        QVERIFY(!error.isEmpty());
        QVERIFY(tab.isModified());
        error.clear();
        QVERIFY(!tab.saveAs(path, &error));   // même fichier : refusé aussi
        QVERIFY(!error.isEmpty());
        QCOMPARE(readFile(path), original);

        // Copie sous un autre nom : UTF-8 valide, original intact, puis enregistrement normal.
        const QString copy = tmp.filePath(QStringLiteral("copie.txt"));
        QVERIFY(tab.saveAs(copy));
        QVERIFY(!tab.hasInvalidUtf8());
        QVERIFY(readFile(copy).startsWith("xcaf\xEF\xBF\xBD"));
        QCOMPARE(readFile(path), original);
        QVERIFY(tab.save());
    }

    void utf8InvalideSupprimeDuDisque()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("binaire.bin"));
        writeFile(path, QByteArray("caf\xe9\0\n", 6));
        EditorTab tab;
        QVERIFY(tab.load(path));
        QVERIFY(QFile::remove(path));
        QVERIFY(tab.save());   // plus rien à protéger : le texte est recréé
        QVERIFY(QFile::exists(path));
    }

    void bomGarde()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("bom.txt"));
        writeFile(path, "\xEF\xBB\xBF" "bonjour\n");
        EditorTab tab;
        QVERIFY(tab.load(path));
        QVERIFY(tab.hasBom());
        QVERIFY(!tab.hasInvalidUtf8());
        // Hors du texte : rien d'invisible au début de la première ligne.
        QCOMPARE(tab.text(), QStringLiteral("bonjour\n"));
        QVERIFY(tab.reload());
        QCOMPARE(tab.text(), QStringLiteral("bonjour\n"));
        QVERIFY(tab.hasBom());
        tab.setModified(true);
        QVERIFY(tab.save());
        QCOMPARE(readFile(path), QByteArray("\xEF\xBB\xBF" "bonjour\n"));
        // Fichier sans BOM : aucun ajouté.
        writeFile(path, "salut\n");
        QVERIFY(tab.reload());
        QVERIFY(!tab.hasBom());
        QVERIFY(tab.save());
        QCOMPARE(readFile(path), QByteArray("salut\n"));
    }

    // Fichier réécrit sans cesse (journal, agent) : l'historique ne garde que les lignes changées.
    void rechargementLimiteAuxLignesChangees_data()
    {
        QTest::addColumn<QByteArray>("before");
        QTest::addColumn<QByteArray>("after");
        QTest::addColumn<int>("touched");   // octets retirés + ajoutés
        QTest::newRow("milieu") << QByteArray("un\ndeux\ntrois\n") << QByteArray("un\nDEUX\ntrois\n") << 10;
        QTest::newRow("ajout a la fin") << QByteArray("un\ndeux\n") << QByteArray("un\ndeux\ntrois\n") << 6;
        QTest::newRow("ajout au debut") << QByteArray("un\n") << QByteArray("zero\nun\n") << 5;
        QTest::newRow("ligne repetee") << QByteArray("a\na\n") << QByteArray("a\na\na\n") << 2;
        QTest::newRow("ligne retiree") << QByteArray("a\na\na\n") << QByteArray("a\na\n") << 2;
        QTest::newRow("identique") << QByteArray("un\n") << QByteArray("un\n") << 0;
        QTest::newRow("vide") << QByteArray("un\n") << QByteArray() << 3;
        QTest::newRow("depuis vide") << QByteArray() << QByteArray("un\n") << 3;
        QTest::newRow("accents") << QByteArray("é\nè") << QByteArray("é\né") << 4;
        QTest::newRow("crlf") << QByteArray("a\r\nb\r\nc\r\n") << QByteArray("a\r\nB\r\nc\r\n") << 6;
        QTest::newRow("sans saut final") << QByteArray("a\nb") << QByteArray("a\nb\nc") << 4;
    }

    void rechargementLimiteAuxLignesChangees()
    {
        QFETCH(QByteArray, before);
        QFETCH(QByteArray, after);
        QFETCH(int, touched);
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("a.txt"));
        writeFile(path, before);
        EditorTab tab;
        QVERIFY(tab.load(path));
        int bytes = 0;
        connect(&tab, &QsciScintillaBase::SCN_MODIFIED, &tab, [&bytes](int, int type, const char *, int length) {
            if (type & (QsciScintillaBase::SC_MOD_INSERTTEXT | QsciScintillaBase::SC_MOD_DELETETEXT))
                bytes += length;
        });
        writeFile(path, after);
        QVERIFY(tab.reload());
        QCOMPARE(tab.text(), QString::fromUtf8(after));
        QCOMPARE(bytes, touched);
        QVERIFY(!tab.isModified());
        if (touched == 0)
            return;
        tab.undo();   // une seule action rend la version d'avant
        QCOMPARE(tab.text(), QString::fromUtf8(before));
        tab.redo();
        QCOMPARE(tab.text(), QString::fromUtf8(after));
    }

    void cacheDeMesuresSelonLaPlusLongueLigne()
    {
        const auto cache = [](const EditorTab &e) { return e.SendScintilla(QsciScintillaBase::SCI_GETPOSITIONCACHE); };
        EditorTab editor;
        const long normal = cache(editor);
        editor.setText(QStringLiteral("une ligne ordinaire\n").repeated(5000));
        QCOMPARE(cache(editor), normal);   // gros fichier, lignes courtes : rien de plus en mémoire
        // Longue ligne au milieu du texte collé.
        editor.append(QStringLiteral("a\n") + QString(EditorTab::LongLine * 4, QLatin1Char('x')) + QStringLiteral("\nb"));
        const long grown = cache(editor);
        QVERIFY(grown > normal);
        editor.append(QStringLiteral("c"));
        QCOMPARE(cache(editor), grown);
        editor.append(QString(EditorTab::MaxMeasuredSegments * 4, QLatin1Char('y')));
        QCOMPARE(cache(editor), long(EditorTab::MaxMeasuredSegments));   // plafond
    }

    void accessibiliteReveilleeParUnLecteurDEcran()
    {
        const auto textOf = [](EditorTab &e) { return QAccessible::queryAccessibleInterface(&e)->textInterface(); };
        const bool before = QAccessible::isActive();
        QAccessible::setActive(false);
        EditorTab editor;
        editor.setText(QStringLiteral("bonjour"));
        editor.show();
        QVERIFY(!textOf(editor));
        QAccessible::setActive(true);
        QVERIFY(textOf(editor));   // éditeur déjà ouvert
        QCOMPARE(textOf(editor)->characterCount(), 7);
        EditorTab later;
        QVERIFY(textOf(later));
        QAccessible::setActive(before);
    }

    void texteEntreDeuxPositions()
    {
        EditorTab editor;
        editor.setText(QStringLiteral("aébc"));
        QCOMPARE(editor.readRange(1, 4), QStringLiteral("éb"));
        QCOMPARE(editor.readRange(3, 3), QString());
        QCOMPARE(editor.readRange(0, 5), QStringLiteral("aébc"));
    }

    void menuContextuelAvecLesActionsAjoutees()
    {
        EditorTab editor;
        QAction comment(QStringLiteral("IA : commenter"));
        QAction explain(QStringLiteral("IA : expliquer"));
        editor.setContextActions({&comment, &explain});
        const std::unique_ptr<QMenu> menu = editor.contextMenu();
        // Seulement les actions posées : pas le menu de QScintilla (couper, copier…).
        QCOMPARE(menu->actions(), (QList<QAction *>{&comment, &explain}));
    }

    void menuContextuelActionDetruite()
    {
        EditorTab editor;
        {
            QAction gone(QStringLiteral("x"));
            editor.setContextActions({&gone});
        }
        QVERIFY(editor.contextMenu()->isEmpty());
    }

    // Problème sur la ligne vide de fin de fichier : au moins un caractère souligné.
    void problemeSurLaDerniereLigneVide()
    {
        EditorTab editor;
        editor.setText(QStringLiteral("def f():\n"));   // octets 0-8, ligne 1 vide
        editor.setProblems({{1, 0, 1, 0, LintProblem::Severity::Error, QStringLiteral("E"), QStringLiteral("fin")}});
        const auto &p = editor.problems().at(0);
        QCOMPARE(std::pair(p.start, p.end), std::pair(8L, 9L));   // le saut de ligne qui précède
        QCOMPARE(editor.problemTextAt(8), QStringLiteral("E : fin"));
        // Aller au problème : sur sa ligne, pas sur celle d'avant.
        int line = -1, column = -1;
        editor.goTo(0);
        QCOMPARE(editor.goToProblem(1)->code, QStringLiteral("E"));
        editor.getCursorPosition(&line, &column);
        QCOMPARE(std::pair(line, column), std::pair(1, 0));
        // Avant puis arrière : tous les problèmes sont parcourus, le curseur ne bloque pas sur B.
        EditorTab both;
        both.setText(QStringLiteral("def f():\n"));
        both.setProblems({{0, 0, 0, 3, LintProblem::Severity::Error, QStringLiteral("A"), {}},
                          {1, 0, 1, 0, LintProblem::Severity::Error, QStringLiteral("B"), {}}});
        both.goTo(0);
        QCOMPARE(both.goToProblem(1)->code, QStringLiteral("B"));
        QCOMPARE(both.goToProblem(-1)->code, QStringLiteral("A"));
        both.getCursorPosition(&line, &column);
        QCOMPARE(std::pair(line, column), std::pair(0, 0));
        QCOMPARE(both.goToProblem(-1)->code, QStringLiteral("B"));
        QCOMPARE(both.goToProblem(1)->code, QStringLiteral("A"));
        // Problème au-delà du texte, fichier fini par un saut de ligne : pareil.
        both.setProblems({{0, 0, 0, 3, LintProblem::Severity::Error, QStringLiteral("A"), {}},
                          {9, 0, 9, 0, LintProblem::Severity::Error, QStringLiteral("C"), {}}});
        both.goTo(0);
        QCOMPARE(both.goToProblem(1)->code, QStringLiteral("C"));
        both.getCursorPosition(&line, &column);
        QCOMPARE(std::pair(line, column), std::pair(1, 0));
        QCOMPARE(both.goToProblem(-1)->code, QStringLiteral("A"));
        QCOMPARE(both.goToProblem(-1)->code, QStringLiteral("C"));
        // Ligne vide au milieu : son propre saut de ligne ; fin d'une ligne non vide : le dernier caractère.
        EditorTab middle;
        middle.setText(QStringLiteral("é\n\nab"));   // octets : 0-2, 3, 4-6
        middle.setProblems({{0, 1, 0, 1, LintProblem::Severity::Info, QStringLiteral("A"), {}},
                            {1, 0, 1, 0, LintProblem::Severity::Info, QStringLiteral("B"), {}}});
        QCOMPARE(std::pair(middle.problems().at(0).start, middle.problems().at(0).end), std::pair(0L, 2L));
        QCOMPARE(std::pair(middle.problems().at(1).start, middle.problems().at(1).end), std::pair(3L, 4L));
        QVERIFY(middle.problemTextAt(2).isEmpty());   // saut de ligne de la ligne 0
        middle.goTo(0);
        QCOMPARE(middle.goToProblem(1)->code, QStringLiteral("B"));
        middle.getCursorPosition(&line, &column);
        QCOMPARE(std::pair(line, column), std::pair(1, 0));
        QCOMPARE(middle.goToProblem(-1)->code, QStringLiteral("A"));
        middle.getCursorPosition(&line, &column);
        QCOMPARE(std::pair(line, column), std::pair(0, 0));
        // Document vide : rien à souligner.
        EditorTab empty;
        empty.setProblems({{0, 0, 0, 0, LintProblem::Severity::Error, {}, {}}});
        QCOMPARE(empty.problems().at(0).end - empty.problems().at(0).start, 0L);
    }
};

QTEST_MAIN(TestEditorTab)
#include "tst_editortab.moc"
