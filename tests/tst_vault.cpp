// Coffre chiffré, avec le vrai gocryptfs (sauté s'il manque, ou sans /dev/fuse) : mots de
// passe, clé de secours, verrouillage, plantage, fenêtres, export et import, trousseau.

#include "app/CommandRegistry.h"
#include "app/FileActions.h"
#include "app/MainWindow.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "notebook/NotebookLocator.h"
#include "notebook/NotebookSpace.h"
#include "notebook/Vault.h"
#include "notebook/VaultArchive.h"
#include "notebook/VaultController.h"
#include "project/FileTree.h"

#include <QAction>
#include <QCloseEvent>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
#include <QProcess>
#include <QSignalSpy>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <csignal>
#include <memory>
#include <unistd.h>

namespace {

const QString Password = QStringLiteral("un secret à moi");
const QString Other = QStringLiteral("un autre secret");

} // namespace

class TestVault : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;
    QTemporaryDir m_runtime;
    QString m_root, m_dir, m_config, m_key;
    QStringList m_answers;   // mots de passe donnés, dans l'ordre ; vide : annuler
    QString m_rescue;
    QString m_lastQuestion;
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
    void configure(const QString &dir, const QByteArray &more = {})
    {
        write(m_config, "{\"notebook\": {\"path\": \"" + dir.toUtf8() + "\"" + more + "}}");
    }
    VaultPrompts prompts(bool confirm = true)
    {
        VaultPrompts p;
        p.password = [this](const QString &, const QString &) -> std::optional<VaultPrompts::Unlock> {
            ++m_asked;
            if (m_answers.isEmpty())
                return {};
            const QString answer = m_answers.takeFirst();
            return VaultPrompts::Unlock{answer, answer == QLatin1String("?")};
        };
        p.newPassword = [this](const QString &) -> std::optional<QString> {
            return m_answers.isEmpty() ? std::optional<QString>() : m_answers.takeFirst();
        };
        p.rescueKey = [this](const QString &) -> std::optional<QString> {
            return m_rescue.isEmpty() ? std::optional<QString>() : std::exchange(m_rescue, QString());
        };
        p.showKey = [this](const QString &key) { m_key = key; };
        p.confirm = [this, confirm](const QString &question, const QString &) {
            m_lastQuestion = question;
            return confirm;
        };
        return p;
    }
    std::unique_ptr<MainWindow> window()
    {
        auto w = std::make_unique<MainWindow>(m_config);
        w->vault()->setPrompts(prompts());
        w->show();
        return w;
    }
    static bool run(MainWindow &w, const char *id) { return w.commands()->run(QLatin1String(id)); }
    QString notes() const { return Vault(m_dir).notesDir(); }
    Vault::State state() const { return Vault(m_dir).state(); }
    // Coffre avec une note, fermé.
    void makeVault(const QByteArray &note = "texte secret\n")
    {
        QVERIFY(Vault::create(m_dir, Password, &m_key));
        Vault v(m_dir);
        QVERIFY(v.open(Password, 0));
        write(notes() + QStringLiteral("/Paul.md"), note);
        QVERIFY(v.close());
    }
    static pid_t daemon(const QString &point)
    {
        for (const QString &pid : QDir(QStringLiteral("/proc")).entryList(QDir::Dirs)) {
            const QByteArray args = read(QStringLiteral("/proc/%1/cmdline").arg(pid));
            if (args.contains("gocryptfs") && args.contains(point.toUtf8()))
                return pid.toInt();
        }
        return 0;
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (!Vault::isAvailable() || ::access("/dev/fuse", W_OK) != 0)
            QSKIP("gocryptfs ou /dev/fuse absent");
        qputenv("XDG_RUNTIME_DIR", QFile::encodeName(m_runtime.path()));
    }
    void init()
    {
        m_tmp = std::make_unique<QTemporaryDir>();
        m_root = QFileInfo(m_tmp->path()).canonicalFilePath();
        m_dir = m_root + QStringLiteral("/mon cahier, à moi");
        m_config = m_root + QStringLiteral("/config.json");
        QVERIFY(QDir().mkpath(m_dir));
        configure(m_dir);
        m_answers.clear();
        m_rescue.clear();
        m_lastQuestion.clear();
        m_asked = 0;
    }
    void cleanup()
    {
        if (m_dir.isEmpty() || !Vault::isAvailable())
            return;
        QCOMPARE(state(), Vault::State::Closed);   // aucun test ne laisse un coffre ouvert
    }

    void motsDePasse()
    {
        makeVault();
        Vault v(m_dir);
        QCOMPARE(v.open(Other, 0).status, Vault::Status::WrongPassword);
        QCOMPARE(v.state(), Vault::State::Closed);
        // Coffre fermé : rien ne peut s'écrire en clair à la place des notes.
        QFile plain(notes() + QStringLiteral("/fuite.md"));
        QVERIFY(::getuid() == 0 || !plain.open(QIODevice::WriteOnly));
        QVERIFY(v.open(Password, 5));
        QCOMPARE(read(notes() + QStringLiteral("/Paul.md")), QByteArray("texte secret\n"));
        // Ni nom ni texte en clair sur le disque, ni mot de passe dans les processus.
        for (QDirIterator it(m_dir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();) {
            const QString path = it.next();
            QVERIFY(!path.contains(QStringLiteral("Paul")) && !read(path).contains("secret"));
        }
        const pid_t pid = daemon(notes());
        QVERIFY(pid > 0);
        QVERIFY(!read(QStringLiteral("/proc/%1/cmdline").arg(pid)).contains(Password.toUtf8()));
        QVERIFY(!read(QStringLiteral("/proc/%1/environ").arg(pid)).contains(Password.toUtf8()));
        QCOMPARE(QFileInfo(v.runtimeDir()).permissions() & (QFile::ReadGroup | QFile::ReadOther | QFile::ExeOther), QFile::Permissions());
        QVERIFY(v.close());

        QCOMPARE(v.changePassword(Other, Other).status, Vault::Status::WrongPassword);
        QVERIFY(v.changePassword(Password, Other));
        QVERIFY(!QFile::exists(m_dir + QStringLiteral("/gocryptfs.conf.bak")));   // l'ancien mot de passe l'ouvrait
        QCOMPARE(v.open(Password, 0).status, Vault::Status::WrongPassword);
        QVERIFY(v.open(Other, 0) && v.close());
    }

    void cleDeSecours()
    {
        makeVault();
        Vault v(m_dir);
        const QByteArray conf = read(m_dir + QStringLiteral("/gocryptfs.conf"));
        QCOMPARE(v.resetPassword(QString(64, QLatin1Char('0')), Other).status, Vault::Status::WrongPassword);
        QCOMPARE(v.resetPassword(QStringLiteral("abc"), Other).status, Vault::Status::WrongPassword);
        QCOMPARE(read(m_dir + QStringLiteral("/gocryptfs.conf")), conf);   // mauvaise clé : coffre intact
        QString typed = m_key.toUpper();
        for (int i = 56; i > 0; i -= 8)
            typed.insert(i, i % 16 ? QLatin1Char(' ') : QLatin1Char('-'));
        QVERIFY(v.resetPassword(typed, Other));
        QVERIFY(v.open(Other, 0));
        QCOMPARE(read(notes() + QStringLiteral("/Paul.md")), QByteArray("texte secret\n"));
        QVERIFY(v.close());
    }

    void premiereBascule()
    {
        configure(QString());
        {
            auto w = window();
            w->notebookLocator()->setFolderAsker([this] { return m_dir; });
            w->notebookLocator()->setEncrypt(true);
            QVERIFY(run(*w, "notebook:toggle"));           // mot de passe annulé
            QVERIFY(!w->notebook());
            QVERIFY(read(m_config).contains("\"path\": \"\""));   // rien retenu : pas de cahier en clair par erreur
            m_answers = {Password};
            QVERIFY(QDir().mkpath(m_dir));
            QVERIFY(run(*w, "notebook:toggle"));
            QVERIFY(w->inNotebook());
            QCOMPARE(m_key.size(), 64);
            QCOMPARE(m_asked, 0);                          // pas redemandé juste après la création
            QVERIFY(Vault::isVault(m_dir));
            QCOMPARE(w->notebook()->dir(), notes());
            w->close();
            QCOMPARE(state(), Vault::State::Closed);       // dernière fenêtre
        }
    }

    void verrouillerEtRouvrir()
    {
        makeVault();
        auto w = window();
        QVERIFY(run(*w, "notebook:toggle"));
        QVERIFY(!w->notebook());                           // annulé
        m_answers = {Other, Password};
        QVERIFY(run(*w, "notebook:toggle"));
        QCOMPARE(m_asked, 3);
        QVERIFY(w->inNotebook());
        EditorTab *note = w->notebook()->tabs()->openFile(notes() + QStringLiteral("/Paul.md"));
        note->setText(QStringLiteral("tapé à l'instant\n"));
        QVERIFY(run(*w, "notebook:toggle"));
        QVERIFY(run(*w, "notebook:toggle"));
        QCOMPARE(m_asked, 3);                              // une seule fois tant qu'il est ouvert
        note->setText(QStringLiteral("encore\n"));
        QVERIFY(run(*w, "notebook:lock"));
        QVERIFY(!w->notebook() && !w->inNotebook());
        QCOMPARE(state(), Vault::State::Closed);
        m_answers = {Password};
        QVERIFY(run(*w, "notebook:toggle"));
        QCOMPARE(read(notes() + QStringLiteral("/Paul.md")), QByteArray("encore\n"));
        QCOMPARE(w->notebook()->tabs()->count(), 1);       // onglet rouvert
        w->close();
    }

    void conflitGardeEnSecours()
    {
        makeVault();
        auto w = window();
        m_answers = {Password, Password};
        QVERIFY(run(*w, "notebook:toggle"));
        EditorTab *note = w->notebook()->tabs()->openFile(notes() + QStringLiteral("/Paul.md"));
        note->setText(QStringLiteral("ma version\n"));
        write(notes() + QStringLiteral("/Paul.md"), "version d'un autre programme\n");
        QVERIFY(run(*w, "notebook:lock"));                 // sans question
        QCOMPARE(state(), Vault::State::Closed);
        QVERIFY(run(*w, "notebook:toggle"));
        QCOMPARE(read(notes() + QStringLiteral("/Paul.md")), QByteArray("version d'un autre programme\n"));
        bool kept = false;
        for (QDirIterator it(notes() + QStringLiteral("/.inkwell"), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();)
            kept = read(it.next()).contains("ma version") || kept;
        QVERIFY(kept);
        w->close();
    }

    void inactivite()
    {
        makeVault();
        configure(m_dir, ", \"lockAfterMinutes\": 2");
        auto w = window();
        qint64 now = 1000;
        w->vault()->setClock([&now] { return now; });
        m_answers = {Password};
        QVERIFY(run(*w, "notebook:toggle"));
        now += 100;
        QTest::keyClick(w->notebook(), Qt::Key_Shift);
        now += 100;
        w->vault()->checkIdle();
        QVERIFY(w->notebook());                            // servi entre-temps
        // Un dialogue ouvert est annulé, puis le cahier se verrouille.
        now += 30;
        QTimer::singleShot(0, w.get(), [&] { w->vault()->checkIdle(); });
        QInputDialog dialog(w.get());
        QCOMPARE(dialog.exec(), int(QDialog::Rejected));
        QTRY_VERIFY(!w->notebook());
        QCOMPARE(state(), Vault::State::Closed);
        w->close();
    }

    void plantage()
    {
        makeVault();
        QVERIFY(Vault(m_dir).open(Password, 0));           // resté ouvert, plus aucune fenêtre
        auto w = window();
        QCOMPARE(state(), Vault::State::Closed);
        w->close();
        // gocryptfs tué : encore monté, illisible.
        QVERIFY(Vault(m_dir).open(Password, 0));
        ::kill(daemon(notes()), SIGKILL);
        QTRY_COMPARE(state(), Vault::State::Dead);
        w = window();
        QCOMPARE(state(), Vault::State::Closed);
        w->close();
    }

    void coffreTueEnCoursDeFrappe()
    {
        makeVault();
        auto w = window();
        m_answers = {Password, Password};
        QVERIFY(run(*w, "notebook:toggle"));
        EditorTab *note = w->notebook()->tabs()->openFile(notes() + QStringLiteral("/Paul.md"));
        ::kill(daemon(notes()), SIGKILL);
        QTRY_COMPARE(state(), Vault::State::Dead);
        note->setText(QStringLiteral("frappe en cours\n"));
        QVERIFY(!w->notebook()->saveAll());
        QVERIFY(run(*w, "notebook:lock"));
        QVERIFY(w->notebook());                            // le texte n'est nulle part ailleurs
        QVERIFY(run(*w, "notebook:toggle"));
        QVERIFY(run(*w, "notebook:toggle"));
        QVERIFY(w->inNotebook());
        QCOMPARE(read(notes() + QStringLiteral("/Paul.md")), QByteArray("frappe en cours\n"));
        w->close();
    }

    void deuxFenetres()
    {
        makeVault();
        auto a = window();
        auto b = window();
        m_answers = {Password, Password};
        QVERIFY(run(*a, "notebook:toggle"));
        QVERIFY(run(*b, "notebook:toggle"));
        QTRY_VERIFY(b->inNotebook());
        QVERIFY(!a->notebook());
        QCOMPARE(m_asked, 1);                              // gardé d'une fenêtre à l'autre
        b->close();
        QCOMPARE(state(), Vault::State::Open);             // il reste une fenêtre
        QVERIFY(run(*a, "notebook:toggle"));
        QTRY_VERIFY(a->inNotebook());
        QCOMPARE(m_asked, 1);
        b = window();
        QCOMPARE(state(), Vault::State::Open);             // pas pris pour un plantage
        QVERIFY(run(*b, "notebook:lock"));                 // depuis l'autre fenêtre
        QTRY_COMPARE(state(), Vault::State::Closed);
        QVERIFY(!a->notebook() && !b->notebook());
        QVERIFY(run(*b, "notebook:toggle"));
        QTRY_VERIFY(b->inNotebook());
        a->close();
        QCOMPARE(state(), Vault::State::Open);
        b->close();
        QCOMPARE(state(), Vault::State::Closed);
    }

    void corbeille()
    {
        makeVault();
        const QByteArray oldHome = qgetenv("HOME"), oldData = qgetenv("XDG_DATA_HOME");
        const QString home = m_root + QStringLiteral("/maison");
        QVERIFY(QDir().mkpath(home + QStringLiteral("/data")));
        qputenv("HOME", home.toUtf8());
        qputenv("XDG_DATA_HOME", (home + QStringLiteral("/data")).toUtf8());
        auto w = window();
        m_answers = {Password};
        QVERIFY(run(*w, "notebook:toggle"));
        w->notebook()->fileActions()->setConfirmer([](const QString &) { return true; });
        w->notebook()->disconnect(w.get());
        Q_EMIT w->notebook()->fileTree()->trashRequested(notes() + QStringLiteral("/Paul.md"));
        QVERIFY(!QFile::exists(notes() + QStringLiteral("/Paul.md")));
        bool inside = false;                               // dans le coffre, pas en clair ailleurs
        for (QDirIterator it(notes(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();)
            inside = read(it.next()) == "texte secret\n" || inside;
        for (QDirIterator it(home, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();)
            QVERIFY(!read(it.next()).contains("secret"));
        w->close();
        qputenv("HOME", oldHome);
        oldData.isNull() ? qunsetenv("XDG_DATA_HOME") : qputenv("XDG_DATA_HOME", oldData);
        QVERIFY(inside);
    }

    void exporterImporter()
    {
        makeVault("première\n");
        const QString file = m_root + QStringLiteral("/clé usb: copie.tar");
        auto w = window();
        m_answers = {Password};
        QVERIFY(run(*w, "notebook:toggle"));
        w->vault()->exportTo(file);
        QVERIFY(QFileInfo(file).size() > 0);
        QVERIFY(!read(file).contains("premi"));
        QVERIFY(m_lastQuestion.isEmpty());
        w->vault()->exportTo(file);                        // même contenu : rien à demander
        QVERIFY(m_lastQuestion.isEmpty());
        // Fichier plus récent que le cahier : demandé, et refusé ici.
        QFile newer(file);
        QVERIFY(newer.open(QIODevice::ReadWrite) && newer.setFileTime(QDateTime::currentDateTime().addDays(1), QFileDevice::FileModificationTime));
        newer.close();
        const QByteArray before = read(file);
        w->vault()->setPrompts(prompts(false));
        w->vault()->exportTo(file);
        QVERIFY(m_lastQuestion.contains(QStringLiteral("plus récent")));
        QCOMPARE(read(file), before);
        QTest::qWait(2100);
        write(notes() + QStringLiteral("/Paul.md"), "deuxième\n");

        // Mauvais fichiers : refusés sans rien toucher.
        const auto refused = [&](const QString &path) {
            w->vault()->disconnect(w.get());
            QSignalSpy errors(w->vault(), &VaultController::errorOccurred);
            w->importNotebook(path);
            return errors.count() == 1 && Vault::isVault(m_dir);
        };
        write(m_root + QStringLiteral("/faux.tar"), "pas une archive");
        QVERIFY(refused(m_root + QStringLiteral("/faux.tar")));
        const QString trap = m_root + QStringLiteral("/piege");
        write(trap + QStringLiteral("/gocryptfs.conf"), "{}");
        QVERIFY(QFile::link(QStringLiteral("/etc"), trap + QStringLiteral("/lien")));
        QCOMPARE(QProcess::execute(QStringLiteral("tar"), {QStringLiteral("-cf"), trap + QStringLiteral(".tar"), QStringLiteral("-C"), trap, QStringLiteral(".")}), 0);
        QVERIFY(refused(trap + QStringLiteral(".tar")));
        w->close();

        // Cahier actuel plus récent : annoncé ; refusé, puis accepté.
        w = window();
        w->vault()->setPrompts(prompts(false));
        m_answers = {Password, Password};
        QVERIFY(run(*w, "notebook:toggle"));
        w->importNotebook(file);
        QVERIFY(m_lastQuestion.startsWith(QStringLiteral("Attention")));
        QVERIFY(!w->notebook());
        QVERIFY(QDir(m_root).entryList({QStringLiteral("*.import-*"), QStringLiteral("*.ancien-*")}, QDir::Dirs).isEmpty());
        w->vault()->setPrompts(prompts());
        m_answers = {Password, Password};
        w->importNotebook(file);
        QVERIFY(w->inNotebook());
        QCOMPARE(read(notes() + QStringLiteral("/Paul.md")), QByteArray("première\n"));
        w->close();
        const QStringList kept = QDir(m_root).entryList({QStringLiteral("*.ancien-*")}, QDir::Dirs);
        QCOMPARE(kept.size(), 1);
        Vault old(m_root + QLatin1Char('/') + kept.first());
        QVERIFY(old.open(Password, 0));
        QCOMPARE(read(old.notesDir() + QStringLiteral("/Paul.md")), QByteArray("deuxième\n"));
        QVERIFY(old.close());
    }

    void chiffrerUnCahierExistant()
    {
        write(m_dir + QStringLiteral("/Contacts/Léa.md"), "en clair\n");
        auto w = window();
        QVERIFY(run(*w, "notebook:toggle"));
        QCOMPARE(m_asked, 0);
        m_answers = {Password};
        QTimer::singleShot(0, w.get(), [] {});
        QObject::disconnect(w->vault(), &VaultController::encrypted, nullptr, nullptr);   // pas de dialogue
        QVERIFY(run(*w, "notebook:encrypt"));
        QVERIFY(w->inNotebook());
        const QString plain = m_dir;
        m_dir += QStringLiteral("-coffre");
        QVERIFY(Vault::isVault(m_dir));
        QCOMPARE(w->notebook()->dir(), notes());
        QCOMPARE(read(notes() + QStringLiteral("/Contacts/Léa.md")), QByteArray("en clair\n"));
        QCOMPARE(read(plain + QStringLiteral("/Contacts/Léa.md")), QByteArray("en clair\n"));
        QVERIFY(read(m_config).contains("-coffre"));
        w->close();
        m_answers = {Password};
        w = window();
        QVERIFY(run(*w, "notebook:toggle"));
        QVERIFY(w->inNotebook());
        w->close();
    }

    void trousseau()
    {
        makeVault();
        // Faux secret-tool : une valeur dans un fichier.
        const QString bin = m_root + QStringLiteral("/bin");
        const QString store = m_root + QStringLiteral("/trousseau");
        write(bin + QStringLiteral("/secret-tool"),
              "#!/bin/sh\necho \"$@\" >> '" + store.toUtf8() + ".args'\ncase $1 in store) cat > '" + store.toUtf8()
                  + "';; lookup) cat '" + store.toUtf8() + "' 2>/dev/null;; clear) rm -f '" + store.toUtf8() + "';; esac\n");
        QFile::setPermissions(bin + QStringLiteral("/secret-tool"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        const QByteArray path = qgetenv("PATH");
        qputenv("PATH", QByteArray(bin.toUtf8() + ':' + path));
        const auto toggle = [this] {
            auto w = window();
            QVERIFY(run(*w, "notebook:toggle"));
            QVERIFY(w->inNotebook());
            w->close();
        };
        m_answers = {Password};
        toggle();
        QVERIFY(!QFile::exists(store));                    // désactivé par défaut
        configure(m_dir, ", \"keyring\": true");
        m_answers = {Password};
        toggle();
        QCOMPARE(read(store), Password.toUtf8());
        QVERIFY(!read(store + QStringLiteral(".args")).contains(Password.toUtf8()));
        toggle();                                          // sans rien demander
        QCOMPARE(m_asked, 2);
        configure(m_dir);
        m_answers = {Password};
        toggle();
        QVERIFY(!QFile::exists(store));                    // option retirée : oublié
        qputenv("PATH", path);
    }
};

QTEST_MAIN(TestVault)
#include "tst_vault.moc"
