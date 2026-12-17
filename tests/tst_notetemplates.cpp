// Modèles de notes : remplacements, dossier de rangement, modèles fournis, création par ctrl-n.

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "notebook/NewNoteDialog.h"
#include "notebook/NotebookSpace.h"
#include "notebook/NoteTemplates.h"

#include <QAction>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLineEdit>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class TestNoteTemplates : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;
    QString m_root, m_dir;
    const QDateTime m_now{QDate(2026, 12, 17), QTime(9, 5)};

    static void writeFile(const QString &path, const QByteArray &data)
    {
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    static QString readFile(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }
    std::unique_ptr<MainWindow> open()
    {
        auto window = std::make_unique<MainWindow>(m_root + QStringLiteral("/config.json"));
        window->commands()->run(QStringLiteral("notebook:toggle"));
        return window;
    }
    static void create(MainWindow &w, const QString &name, const QString &model)
    {
        w.notebook()->setNoteAsker([=](const QStringList &) { return NotebookSpace::NewNote{name, model}; });
        QVERIFY(w.commands()->run(QStringLiteral("application:new-file")));
    }

private Q_SLOTS:
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        m_root = QFileInfo(m_tmp->path()).canonicalFilePath();
        m_dir = m_root + QStringLiteral("/cahier");
        QVERIFY(QDir().mkpath(m_dir));
        writeFile(m_root + QStringLiteral("/config.json"), "{\"notebook\": {\"path\": \"" + m_dir.toUtf8() + "\"}}");
    }

    void remplacements()
    {
        const auto note = NoteTemplates::fill(
            QStringLiteral("---\r\ntype: x\r\ndossier: \"A/B\"\r\n---\n# {{titre}} {{ date }} {{heure}}\né😊{{curseur}}!{{curseur}} {{inconnu}}\ndossier: non\n"),
            QStringLiteral("Le {{date}}"), m_now);
        QCOMPARE(note.text, QStringLiteral("---\ntype: x\n---\n# Le {{date}} 2026-12-17 09:05\né😊! {{inconnu}}\ndossier: non\n"));
        QCOMPARE(note.folder, QStringLiteral("A/B"));
        QCOMPARE(note.line, 4);
        QCOMPARE(note.column, 2);
        // Sans en-tête : rien n'est retiré.
        QCOMPARE(NoteTemplates::fill(QStringLiteral("dossier: X\n"), {}, m_now).text, QStringLiteral("dossier: X\n"));
        QCOMPARE(NoteTemplates::fill(QStringLiteral("a"), {}, m_now).line, -1);
    }

    void dossierDansLeCahier()
    {
        const NoteTemplates templates(m_dir);
        QCOMPARE(templates.folderPath({}), m_dir);
        QCOMPARE(templates.folderPath(QStringLiteral("Contacts/Amis")), m_dir + QStringLiteral("/Contacts/Amis"));
        QCOMPARE(templates.folderPath(QStringLiteral("/Contacts")), m_dir + QStringLiteral("/Contacts"));
        QVERIFY(templates.folderPath(QStringLiteral("../ailleurs")).isEmpty());
        QVERIFY(QFile::link(m_root, m_dir + QStringLiteral("/sortie")));
        QVERIFY(templates.folderPath(QStringLiteral("sortie/x")).isEmpty());
    }

    void fournisUneSeuleFois()
    {
        {
            auto w = open();
            QCOMPARE(NoteTemplates(m_dir).names(), (QStringList{QStringLiteral("Contact"), QStringLiteral("Projet")}));
            QVERIFY(w->close());
        }
        QVERIFY(QFile::remove(m_dir + QStringLiteral("/Modèles/Projet.md")));
        writeFile(m_dir + QStringLiteral("/Modèles/Contact.md"), "le mien");
        auto w = open();
        QCOMPARE(NoteTemplates(m_dir).names(), QStringList{QStringLiteral("Contact")});
        QCOMPARE(readFile(m_dir + QStringLiteral("/Modèles/Contact.md")), QStringLiteral("le mien"));
    }

    void creeUnContact()
    {
        auto w = open();
        create(*w, QStringLiteral("Dr. Martin"), QStringLiteral("Contact"));
        const QString path = m_dir + QStringLiteral("/Contacts/Dr. Martin.md");
        const QString text = readFile(path);
        QVERIFY(text.startsWith(QStringLiteral("---\ntype: contact\ntéléphone:")));
        QVERIFY(text.contains(QStringLiteral("\n# Dr. Martin\n")));
        QVERIFY(!text.contains(QStringLiteral("{{")) && !text.contains(QStringLiteral("dossier")));
        EditorTab *editor = w->notebook()->tabs()->currentEditor();
        QCOMPARE(editor->filePath(), path);
        QVERIFY(!editor->isModified());
        int line = 0, column = 0;
        editor->getCursorPosition(&line, &column);
        QCOMPARE(line, text.left(text.indexOf(QStringLiteral("# Dr"))).count(QLatin1Char('\n')) + 2);
        // Même nom : refusé, rien d'écrasé.
        QSignalSpy errors(w->notebook(), &NotebookSpace::errorOccurred);
        w->notebook()->disconnect(w.get());
        create(*w, QStringLiteral("Dr. Martin"), {});    // à la racine : permis
        QCOMPARE(errors.size(), 0);
        create(*w, QStringLiteral("Dr. Martin"), QStringLiteral("Contact"));
        QCOMPARE(errors.size(), 1);
        QCOMPARE(readFile(path), text);
    }

    void dossierChoisiAuClicDroit()
    {
        QVERIFY(QDir().mkpath(m_dir + QStringLiteral("/Famille")));
        auto w = open();
        w->notebook()->setNoteAsker([](const QStringList &) { return NotebookSpace::NewNote{QStringLiteral("Léa"), QStringLiteral("Contact")}; });
        w->notebook()->newNote(m_dir + QStringLiteral("/Famille"));
        QVERIFY(QFile::exists(m_dir + QStringLiteral("/Famille/Léa.md")));
        QVERIFY(!QDir(m_dir + QStringLiteral("/Contacts")).exists());
    }

    void dialogue()
    {
        NewNoteDialog dialog({QStringLiteral("Contact"), QStringLiteral("Projet")});
        dialog.show();
        auto *name = dialog.findChild<QLineEdit *>();
        QTest::keyClicks(name, QStringLiteral(" Paul "));
        QCOMPARE(dialog.name(), QStringLiteral("Paul"));
        QVERIFY(dialog.templateName().isEmpty());
        QTest::keyClick(name, Qt::Key_Down);
        QTest::keyClick(name, Qt::Key_Down);
        QCOMPARE(dialog.templateName(), QStringLiteral("Projet"));
        QTest::keyClick(name, Qt::Key_Up);
        QCOMPARE(dialog.templateName(), QStringLiteral("Contact"));
        QTest::keyClick(name, Qt::Key_Return);
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
    }
};

QTEST_MAIN(TestNoteTemplates)
#include "tst_notetemplates.moc"
