// Export chiffré du cahier, avec le vrai gpg (sauté s'il manque) : aller-retour, phrase de
// passe fausse, fichiers piégés, questions de NotebookTransfer, import depuis la fenêtre.

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "notebook/NotebookArchive.h"
#include "notebook/NotebookSpace.h"
#include "notebook/NotebookTransfer.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

namespace {

const QString Passphrase = QStringLiteral("une phrase à moi");
const QString Other = QStringLiteral("une autre phrase");

} // namespace

class TestNotebookArchive : public QObject
{
    Q_OBJECT

    QTemporaryDir m_gnupg;
    std::unique_ptr<QTemporaryDir> m_tmp;
    QString m_root, m_dir, m_config;
    QStringList m_answers;   // phrases de passe données, dans l'ordre ; vide : annuler
    QString m_lastQuestion, m_lastError;
    bool m_confirm = true;
    int m_asked = 0;

    static void write(const QString &path, const QByteArray &data)
    {
        QVERIFY(QDir().mkpath(QFileInfo(path).path()));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QCOMPARE(f.write(data), data.size());
    }
    static QByteArray read(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<absent>");
    }
    // Chemins relatifs des fichiers de dir, cachés compris, triés.
    static QStringList files(const QString &dir)
    {
        QStringList list;
        for (QDirIterator it(dir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();)
            list << QDir(dir).relativeFilePath(it.next());
        list.sort();
        return list;
    }
    // Restes d'un export ou d'un import à côté du cahier.
    QStringList leftovers() const
    {
        return QDir(m_root).entryList({QStringLiteral("*.import-*"), QStringLiteral("*.partiel"), QStringLiteral("*.tar")},
                                      QDir::AllEntries | QDir::Hidden);
    }
    ArchivePrompts prompts()
    {
        ArchivePrompts p;
        p.passphrase = [this](const QString &, const QString &error) -> std::optional<QString> {
            ++m_asked;
            m_lastError = error;
            return m_answers.isEmpty() ? std::optional<QString>() : m_answers.takeFirst();
        };
        p.newPassphrase = [this](const QString &) -> std::optional<QString> {
            return m_answers.isEmpty() ? std::optional<QString>() : m_answers.takeFirst();
        };
        p.confirm = [this](const QString &question, const QString &) {
            m_lastQuestion = question;
            return m_confirm;
        };
        return p;
    }
    // Chiffre plain avec gpg, comme le ferait n'importe qui.
    bool encrypt(const QString &plain, const QString &out)
    {
        QProcess gpg;
        gpg.start(QStringLiteral("gpg"), {QStringLiteral("--batch"), QStringLiteral("--yes"), QStringLiteral("--quiet"),
                                         QStringLiteral("--pinentry-mode"), QStringLiteral("loopback"),
                                         QStringLiteral("--passphrase-fd"), QStringLiteral("0"),
                                         QStringLiteral("--symmetric"), QStringLiteral("--output"), out, plain});
        gpg.write(Passphrase.toUtf8() + '\n');
        gpg.closeWriteChannel();
        return gpg.waitForFinished(30000) && gpg.exitCode() == 0;
    }
    QString exportNotes(const QString &name = QStringLiteral("copie.tar.gpg"))
    {
        const QString file = m_root + QLatin1Char('/') + name;
        QString error;
        if (!NotebookArchive::write(m_dir, file, Passphrase, NotebookArchive::newestNote(m_dir), nullptr, &error))
            qWarning() << error;
        return file;
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (!NotebookArchive::isAvailable())
            QSKIP("gpg absent");
        // Trousseau et agent propres au test : rien ne touche ~/.gnupg.
        QFile::setPermissions(m_gnupg.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("GNUPGHOME", QFile::encodeName(m_gnupg.path()));
    }
    void cleanupTestCase()
    {
        QProcess::execute(QStringLiteral("gpgconf"), {QStringLiteral("--kill"), QStringLiteral("gpg-agent")});
    }
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        m_root = QFileInfo(m_tmp->path()).canonicalFilePath();
        m_dir = m_root + QStringLiteral("/mon cahier, à moi");
        m_config = m_root + QStringLiteral("/config.json");
        write(m_dir + QStringLiteral("/Contacts/Léa.md"), "texte secret\n");
        write(m_dir + QStringLiteral("/Accueil.md"), "# Accueil\n");
        write(NotebookSpace::stateDir(m_dir) + QStringLiteral("/index.json"), "{}");
        write(m_config, "{\"notebook\": {\"path\": \"" + m_dir.toUtf8() + "\"}}");
        m_answers.clear();
        m_lastQuestion.clear();
        m_lastError.clear();
        m_confirm = true;
        m_asked = 0;
    }

    void allerRetour()
    {
        const QDateTime newest = NotebookArchive::newestNote(m_dir);
        const QString file = exportNotes(QStringLiteral("clé usb: copie.tar.gpg"));
        QVERIFY(QFileInfo(file).size() > 0);
        QVERIFY(!read(file).contains("secret") && !read(file).contains("Contacts"));
        QCOMPARE(QFileInfo(file).permissions() & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
        QCOMPARE(QFileInfo(file).lastModified(), newest);
        QCOMPARE(leftovers(), QStringList());   // ni tar en clair ni fichier partiel

        QString error;
        const QString stage = NotebookArchive::extract(file, Passphrase, m_dir, nullptr, &error);
        QVERIFY2(!stage.isEmpty(), qPrintable(error));
        // L'état d'Inkwell (index, session, copies de secours) ne voyage pas.
        QCOMPARE(files(stage), (QStringList{QStringLiteral("Accueil.md"), QStringLiteral("Contacts/Léa.md")}));
        QCOMPARE(read(stage + QStringLiteral("/Contacts/Léa.md")), QByteArray("texte secret\n"));
        QVERIFY(QDir(stage).removeRecursively());
        QCOMPARE(leftovers(), QStringList());
    }

    void phraseDePasseFausse()
    {
        const QString file = exportNotes();
        QString error;
        NotebookArchive::Failure failure = NotebookArchive::Failure::None;
        QVERIFY(NotebookArchive::extract(file, Other, m_dir, nullptr, &error, &failure).isEmpty());
        QCOMPARE(failure, NotebookArchive::Failure::BadPassphrase);
        QVERIFY(!error.isEmpty());
        QCOMPARE(leftovers(), QStringList());
    }

    void fichiersRefuses()
    {
        QString error;
        NotebookArchive::Failure failure = NotebookArchive::Failure::None;
        // Pas un export.
        write(m_root + QStringLiteral("/faux.tar.gpg"), "pas un export");
        QVERIFY(NotebookArchive::extract(m_root + QStringLiteral("/faux.tar.gpg"), Passphrase, m_dir, nullptr, &error,
                                         &failure).isEmpty());
        QCOMPARE(failure, NotebookArchive::Failure::Other);
        QVERIFY(!error.isEmpty());
        // Bien chiffré, mais pas une archive.
        write(m_root + QStringLiteral("/texte"), "du texte\n");
        QVERIFY(encrypt(m_root + QStringLiteral("/texte"), m_root + QStringLiteral("/texte.gpg")));
        QVERIFY(NotebookArchive::extract(m_root + QStringLiteral("/texte.gpg"), Passphrase, m_dir, nullptr, &error).isEmpty());
        // Archive avec un lien vers l'extérieur.
        const QString trap = m_root + QStringLiteral("/piege");
        write(trap + QStringLiteral("/note.md"), "x");
        QVERIFY(QFile::link(QStringLiteral("/etc"), trap + QStringLiteral("/lien")));
        QCOMPARE(QProcess::execute(QStringLiteral("tar"), {QStringLiteral("-cf"), m_root + QStringLiteral("/piege.tar"),
                                                           QStringLiteral("-C"), trap, QStringLiteral(".")}), 0);
        QVERIFY(encrypt(m_root + QStringLiteral("/piege.tar"), m_root + QStringLiteral("/piege.tar.gpg")));
        QVERIFY(NotebookArchive::extract(m_root + QStringLiteral("/piege.tar.gpg"), Passphrase, m_dir, nullptr, &error).isEmpty());
        QVERIFY(error.contains(QStringLiteral("refusée")));
        // Chemin qui remonte : rien n'est écrit hors du dossier d'arrivée.
        const QString outside = m_root + QStringLiteral("/dehors.md");
        write(outside, "y");
        QCOMPARE(QProcess::execute(QStringLiteral("tar"), {QStringLiteral("-cPf"), m_root + QStringLiteral("/remonte.tar"),
                                                           QStringLiteral("--transform=s,^,../,"), outside}), 0);
        QVERIFY(QFile::remove(outside));
        QVERIFY(encrypt(m_root + QStringLiteral("/remonte.tar"), m_root + QStringLiteral("/remonte.tar.gpg")));
        const QString stage = NotebookArchive::extract(m_root + QStringLiteral("/remonte.tar.gpg"), Passphrase, m_dir,
                                                       nullptr, &error);
        QVERIFY(!QFile::exists(outside));
        if (!stage.isEmpty())   // QDir("") : le dossier courant
            QVERIFY(QDir(stage).removeRecursively());
        // L'export ne va pas dans le cahier lui-même.
        QVERIFY(!NotebookArchive::write(m_dir, m_dir + QStringLiteral("/copie.tar.gpg"), Passphrase, {}, nullptr, &error));
        QVERIFY(!QFile::exists(m_dir + QStringLiteral("/copie.tar.gpg")));
        QVERIFY(QDir(m_root).entryList({QStringLiteral("*.import-*")}, QDir::AllEntries | QDir::Hidden).isEmpty());
    }

    // Le tar en clair passe par le cahier (disque chiffré), jamais à côté du fichier exporté.
    void tarEnClairDansLeCahier()
    {
        QCOMPARE(NotebookArchive::workDir(m_dir), NotebookSpace::stateDir(m_dir));
        const QString file = exportNotes();
        QVERIFY(QFileInfo(file).size() > 0);
        QCOMPARE(QDir(NotebookArchive::workDir(m_dir)).entryList({QStringLiteral("*.tar")}, QDir::Files | QDir::Hidden),
                 QStringList());
        QCOMPARE(leftovers(), QStringList());
        // Un état d'Inkwell remplacé par un lien : le tar irait ailleurs, refusé.
        QVERIFY(QDir(NotebookSpace::stateDir(m_dir)).removeRecursively());
        QVERIFY(QDir().mkpath(m_root + QStringLiteral("/ailleurs")));
        QVERIFY(QFile::link(m_root + QStringLiteral("/ailleurs"), NotebookSpace::stateDir(m_dir)));
        QString error;
        QVERIFY(!NotebookArchive::write(m_dir, m_root + QStringLiteral("/autre.tar.gpg"), Passphrase, {}, nullptr, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(QDir(m_root + QStringLiteral("/ailleurs")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), QStringList());
    }

    // Un cahier avec un lien ne s'exporte pas : son import serait refusé.
    void lienRefuseALExport()
    {
        QVERIFY(QFile::link(QStringLiteral("Accueil.md"), m_dir + QStringLiteral("/Contacts/raccourci.md")));
        QVERIFY(QFile::link(QStringLiteral("/etc"), NotebookSpace::stateDir(m_dir) + QStringLiteral("/lien")));
        QCOMPARE(NotebookArchive::firstOddEntry(m_dir), QStringLiteral("Contacts/raccourci.md"));
        QString error;
        const QString file = m_root + QStringLiteral("/copie.tar.gpg");
        QVERIFY(!NotebookArchive::write(m_dir, file, Passphrase, {}, nullptr, &error));
        QVERIFY2(error.contains(QStringLiteral("Contacts/raccourci.md")), qPrintable(error));
        QVERIFY(!QFile::exists(file));
        // Le lien de l'état d'Inkwell, lui, ne voyage pas : il ne gêne pas.
        QVERIFY(QFile::remove(m_dir + QStringLiteral("/Contacts/raccourci.md")));
        QCOMPARE(NotebookArchive::firstOddEntry(m_dir), QString());
        QVERIFY(NotebookArchive::write(m_dir, file, Passphrase, {}, nullptr, &error));
    }

    // Bombe de compression : gpg s'arrête au plafond, rien ne reste.
    void bombeDeCompression()
    {
        write(m_dir + QStringLiteral("/gros.md"), QByteArray(4 * 1024 * 1024, '\0'));
        const QString file = exportNotes();
        QVERIFY(QFileInfo(file).size() < 512 * 1024);   // bien compressé
        QString error;
        NotebookArchive::Failure failure = NotebookArchive::Failure::None;
        QVERIFY(NotebookArchive::extract(file, Passphrase, m_dir, nullptr, &error, &failure, 1024 * 1024).isEmpty());
        QCOMPARE(failure, NotebookArchive::Failure::Other);
        QVERIFY2(error.contains(QStringLiteral("trop grande")), qPrintable(error));
        QCOMPARE(leftovers(), QStringList());
        // Plafond par défaut : la place libre du disque, assez pour ce cahier.
        QVERIFY(NotebookArchive::importLimit(m_dir) > 0);
        const QString stage = NotebookArchive::extract(file, Passphrase, m_dir, nullptr, &error);
        QVERIFY2(!stage.isEmpty(), qPrintable(error));
        QVERIFY(QDir(stage).removeRecursively());
    }

    void questionsDeLExport()
    {
        NotebookTransfer transfer(nullptr);
        transfer.setPrompts(prompts());
        const QString file = m_root + QStringLiteral("/copie.tar.gpg");
        QVERIFY(!transfer.exportTo(m_dir, file));   // phrase de passe : annulé
        QVERIFY(!QFile::exists(file));
        m_answers = {Passphrase};
        QVERIFY(transfer.exportTo(m_dir, file));
        QVERIFY(m_lastQuestion.isEmpty());
        // Fichier plus récent que le cahier : demandé, et refusé ici.
        QFile newer(file);
        QVERIFY(newer.open(QIODevice::ReadWrite)
                && newer.setFileTime(QDateTime::currentDateTime().addDays(1), QFileDevice::FileModificationTime));
        newer.close();
        const QByteArray before = read(file);
        m_confirm = false;
        m_answers = {Passphrase};
        QVERIFY(!transfer.exportTo(m_dir, file));
        QVERIFY(m_lastQuestion.contains(QStringLiteral("plus récent")));
        QCOMPARE(read(file), before);
    }

    void questionsDeLImport()
    {
        const QString file = exportNotes();
        QTest::qWait(2100);
        write(m_dir + QStringLiteral("/Accueil.md"), "# Accueil, plus récent\n");
        NotebookTransfer transfer(nullptr);
        transfer.setPrompts(prompts());

        // Phrase fausse : redemandée avec l'erreur ; puis annulé : rien ne bouge.
        m_answers = {Other};
        QVERIFY(!transfer.importFrom(file, m_dir, NotebookArchive::newestNote(m_dir)));
        QCOMPARE(m_asked, 2);
        QVERIFY(!m_lastError.isEmpty());
        // Cahier actuel plus récent : annoncé ; refusé.
        m_confirm = false;
        m_answers = {Passphrase};
        QVERIFY(!transfer.importFrom(file, m_dir, NotebookArchive::newestNote(m_dir)));
        QVERIFY(m_lastQuestion.startsWith(QStringLiteral("Attention")));
        QCOMPARE(read(m_dir + QStringLiteral("/Accueil.md")), QByteArray("# Accueil, plus récent\n"));
        QCOMPARE(leftovers(), QStringList());
        // Accepté : l'actuel est gardé à côté.
        m_confirm = true;
        m_answers = {Passphrase};
        QVERIFY(transfer.importFrom(file, m_dir, NotebookArchive::newestNote(m_dir)));
        QCOMPARE(read(m_dir + QStringLiteral("/Accueil.md")), QByteArray("# Accueil\n"));
        const QStringList kept = QDir(m_root).entryList({QStringLiteral("*.ancien-*")}, QDir::Dirs);
        QCOMPARE(kept.size(), 1);
        QCOMPARE(read(m_root + QLatin1Char('/') + kept.first() + QStringLiteral("/Accueil.md")),
                 QByteArray("# Accueil, plus récent\n"));
        // Dossier absent : créé sans question.
        const QString fresh = m_root + QStringLiteral("/neuf");
        m_lastQuestion.clear();
        m_answers = {Passphrase};
        QVERIFY(transfer.importFrom(file, fresh, {}));
        QVERIFY(m_lastQuestion.isEmpty());
        QCOMPARE(read(fresh + QStringLiteral("/Contacts/Léa.md")), QByteArray("texte secret\n"));
    }

    void depuisLaFenetre()
    {
        const QString file = exportNotes();
        QTest::qWait(2100);
        write(m_dir + QStringLiteral("/Accueil.md"), "modifié\n");
        auto w = std::make_unique<MainWindow>(m_config);
        w->notebookTransfer()->setPrompts(prompts());
        w->show();
        QVERIFY(w->commands()->run(QStringLiteral("notebook:toggle")));
        QVERIFY(w->inNotebook());
        // Annulé : le cahier revient tel quel.
        w->importNotebook(file);
        QVERIFY(w->inNotebook());
        QCOMPARE(read(m_dir + QStringLiteral("/Accueil.md")), QByteArray("modifié\n"));
        m_answers = {Passphrase};
        w->importNotebook(file);
        QVERIFY(w->inNotebook());
        QCOMPARE(w->notebook()->dir(), m_dir);
        QCOMPARE(read(m_dir + QStringLiteral("/Accueil.md")), QByteArray("# Accueil\n"));
        // L'export depuis la fenêtre passe par la même phrase de passe.
        const QString again = m_root + QStringLiteral("/encore.tar.gpg");
        m_answers = {Passphrase};
        QVERIFY(w->notebookTransfer()->exportTo(w->notebook()->dir(), again));
        w->close();
        QString error;
        const QString stage = NotebookArchive::extract(again, Passphrase, m_dir, nullptr, &error);
        QVERIFY2(!stage.isEmpty(), qPrintable(error));
        QCOMPARE(read(stage + QStringLiteral("/Accueil.md")), QByteArray("# Accueil\n"));
    }
};

QTEST_MAIN(TestNotebookArchive)
#include "tst_notebookarchive.moc"
