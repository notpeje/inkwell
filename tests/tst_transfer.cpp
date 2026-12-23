// Appli « Transferts » contre un vrai curl et un petit serveur FTP local.

#include "FakeFtpServer.h"

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "net/CurlCommand.h"
#include "transfer/FilePane.h"
#include "transfer/RemoteModel.h"
#include "transfer/TransferQueue.h"
#include "transfer/TransferSpace.h"

#include <QComboBox>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeView>

#include <memory>

class TestTransfer : public QObject
{
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> m_tmp;
    std::unique_ptr<FakeFtpServer> m_server;
    std::unique_ptr<MainWindow> m_window;
    TransferSpace *m_space = nullptr;
    QString m_remote, m_local;
    int m_questions = 0;

    static void write(const QString &path, const QByteArray &data)
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    static QByteArray read(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(absent)");
    }
    void selectRemote(const QString &name)
    {
        RemoteModel *model = m_space->remoteModel();
        for (int row = 0; row < model->rowCount(); ++row) {
            if (model->entry(row).name == name) {
                m_space->remotePane()->view()->setCurrentIndex(model->index(row, 0));
                return;
            }
        }
        QFAIL(qPrintable(name));
    }
    int rowOf(const QString &name) const
    {
        for (int row = 0; row < m_space->remoteModel()->rowCount(); ++row)
            if (m_space->remoteModel()->entry(row).name == name)
                return row;
        return -1;
    }

private Q_SLOTS:
    void init()
    {
        if (QStandardPaths::findExecutable(QStringLiteral("curl")).isEmpty())
            QSKIP("curl absent");
        m_tmp = std::make_unique<QTemporaryDir>();
        m_remote = m_tmp->filePath(QStringLiteral("distant"));
        m_local = m_tmp->filePath(QStringLiteral("local"));
        QVERIFY(QDir().mkpath(m_remote + QStringLiteral("/sous/fond")));
        QVERIFY(QDir().mkpath(m_local));
        write(m_remote + QStringLiteral("/page é.txt"), "bonjour");
        write(m_remote + QStringLiteral("/sous/fond/x"), "profond");
        write(m_remote + QStringLiteral("/sous/vide"), "");
        m_server = std::make_unique<FakeFtpServer>(m_remote);
        const QString config = m_tmp->filePath(QStringLiteral("config.json"));
        const QJsonObject server{{QStringLiteral("name"), QStringLiteral("essai")},
                                 {QStringLiteral("protocol"), QStringLiteral("ftp")},
                                 {QStringLiteral("host"), QStringLiteral("127.0.0.1")},
                                 {QStringLiteral("port"), m_server->serverPort()},
                                 {QStringLiteral("user"), QStringLiteral("moi")},
                                 {QStringLiteral("password"), QString::fromLatin1(m_server->password)}};
        QJsonObject second = server;
        second.insert(QStringLiteral("name"), QStringLiteral("autre"));
        write(config, QJsonDocument(QJsonObject{{QStringLiteral("servers"), QJsonArray{server, second}}}).toJson());
        QFile::setPermissions(config, QFile::ReadOwner | QFile::WriteOwner);
        m_window = std::make_unique<MainWindow>(config);
        QVERIFY(m_window->commands()->run(QStringLiteral("app:transfer")));
        m_space = qobject_cast<TransferSpace *>(m_window->transferSpace());
        QVERIFY(m_space);
        m_questions = 0;
        m_space->setConfirm([this](const QString &) { ++m_questions; return true; });
        m_space->setLocalDir(m_local);
        m_space->toggleConnection();
        QTRY_VERIFY_WITH_TIMEOUT(m_space->isConnected(), 10000);
    }
    void cleanup()
    {
        m_window.reset();
        m_server.reset();
        m_tmp.reset();
    }

    void parcourir()
    {
        QCOMPARE(m_space->remotePane()->path(), QStringLiteral("/"));
        QCOMPARE(m_space->remoteModel()->rowCount(), 2);
        QCOMPARE(m_space->remoteModel()->entry(0).name, QStringLiteral("sous"));   // dossier en tête
        m_space->openRemoteDir(QStringLiteral("/sous"));
        QTRY_COMPARE(m_space->remotePane()->path(), QStringLiteral("/sous"));
        QCOMPARE(m_space->remoteModel()->rowCount(), 2);
        // Dossier absent : on reste où l'on est.
        m_space->openRemoteDir(QStringLiteral("/nulle/part"));
        QTest::qWait(300);
        QCOMPARE(m_space->remotePane()->path(), QStringLiteral("/sous"));
        QVERIFY(m_space->isConnected());
    }

    void mauvaisMotDePasse()
    {
        m_space->toggleConnection();
        QVERIFY(!m_space->isConnected());
        m_server->password = "autre";
        m_space->toggleConnection();
        QTRY_VERIFY(m_space->remotePane()->placeholder().contains(QStringLiteral("mot de passe refusé")));
        QVERIFY(!m_space->isConnected());
    }

    void recevoirUnDossier()
    {
        selectRemote(QStringLiteral("sous"));
        m_space->downloadSelection();
        QTRY_VERIFY_WITH_TIMEOUT(!m_space->queue()->isActive(), 10000);
        QCOMPARE(read(m_local + QStringLiteral("/sous/fond/x")), QByteArray("profond"));
        QCOMPARE(read(m_local + QStringLiteral("/sous/vide")), QByteArray());
        QCOMPARE(m_space->queue()->count(TransferQueue::State::Failed), 0);
    }

    void nomPiegeIgnore()
    {
        // Le serveur annonce un nom qui sortirait du dossier de réception.
        m_server->extraListing = "-rw-r--r-- 1 a b 1 Dec 23 18:09 ../evade\r\n";
        m_space->queue()->download(RemoteSite(m_window->config()->servers().first()), QStringLiteral("/"),
                                   m_local + QStringLiteral("/copie"), true);
        QTRY_VERIFY_WITH_TIMEOUT(!m_space->queue()->isActive(), 10000);
        QVERIFY(QFile::exists(m_local + QStringLiteral("/copie/page é.txt")));
        QVERIFY(!QFile::exists(m_local + QStringLiteral("/evade")));
        QCOMPARE(m_space->queue()->count(TransferQueue::State::Failed), 1);   // signalé
    }

    void envoyer()
    {
        QVERIFY(QDir().mkpath(m_local + QStringLiteral("/site/img")));
        write(m_local + QStringLiteral("/site/index.html"), "<h1>");
        write(m_local + QStringLiteral("/site/img/a #1.png"), QByteArray(200000, 'p'));
        const RemoteSite site(m_window->config()->servers().first());
        m_space->queue()->upload(site, m_local + QStringLiteral("/site"), QStringLiteral("/site"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_space->queue()->isActive(), 10000);
        QCOMPARE(read(m_remote + QStringLiteral("/site/index.html")), QByteArray("<h1>"));
        QCOMPARE(read(m_remote + QStringLiteral("/site/img/a #1.png")).size(), 200000);
        QTRY_VERIFY(m_space->remoteModel()->containsName(QStringLiteral("site")));   // liste relue
        // Un retour à la ligne dans un nom couperait la commande.
        write(m_local + QStringLiteral("/a\nDELE b"), "x");
        m_space->queue()->upload(site, m_local + QStringLiteral("/a\nDELE b"), QStringLiteral("/a\nDELE b"));
        QCOMPARE(m_space->queue()->count(TransferQueue::State::Failed), 1);
    }

    void remplacerDemande()
    {
        write(m_local + QStringLiteral("/page é.txt"), "à moi");
        selectRemote(QStringLiteral("page é.txt"));
        m_space->setConfirm([](const QString &) { return false; });
        m_space->downloadSelection();
        QCOMPARE(m_space->queue()->rowCount(), 0);
        m_space->setConfirm([](const QString &) { return true; });
        m_space->downloadSelection();
        QTRY_VERIFY(!m_space->queue()->isActive());
        QCOMPARE(read(m_local + QStringLiteral("/page é.txt")), QByteArray("bonjour"));
    }

    void echecGardeLeFichier()
    {
        write(m_local + QStringLiteral("/page é.txt"), "à moi");
        QVERIFY(QFile::remove(m_remote + QStringLiteral("/page é.txt")));
        selectRemote(QStringLiteral("page é.txt"));
        m_space->downloadSelection();
        QTRY_COMPARE(m_space->queue()->count(TransferQueue::State::Failed), 1);
        QCOMPARE(read(m_local + QStringLiteral("/page é.txt")), QByteArray("à moi"));
        QCOMPARE(QDir(m_local).entryList(QDir::Files).size(), 1);   // pas de .ik-part
        write(m_remote + QStringLiteral("/page é.txt"), "revenu");
        m_space->queue()->retryFailed();
        QTRY_COMPARE(read(m_local + QStringLiteral("/page é.txt")), QByteArray("revenu"));
    }

    void toutArreter()
    {
        m_server->stall = true;
        selectRemote(QStringLiteral("page é.txt"));
        m_space->downloadSelection();
        m_space->downloadSelection();
        QTRY_VERIFY(m_server->commands.last().startsWith("RETR"));
        // Fermer la fenêtre demande d'abord.
        m_space->setConfirm([](const QString &) { return false; });
        QVERIFY(!m_window->close());
        m_space->queue()->cancelAll();
        QVERIFY(!m_space->queue()->isActive());
        QCOMPARE(m_space->queue()->count(TransferQueue::State::Cancelled), 2);
        QVERIFY(QDir(m_local).isEmpty());
        m_space->queue()->clearFinished();
        QCOMPARE(m_space->queue()->rowCount(), 0);
    }

    void renommerSupprimerCreer()
    {
        m_space->setAskName([](const QString &, const QString &) { return QStringLiteral("neuf \"1\""); });
        selectRemote(QStringLiteral("page é.txt"));
        m_space->renameSelected(true);
        QTRY_VERIFY(rowOf(QStringLiteral("neuf \"1\"")) >= 0);
        selectRemote(QStringLiteral("neuf \"1\""));
        m_space->removeSelected(true);
        QCOMPARE(m_questions, 1);
        QTRY_COMPARE(m_space->remoteModel()->rowCount(), 1);
        m_space->setAskName([](const QString &, const QString &) { return QStringLiteral("créé"); });
        m_space->makeFolder(true);
        QTRY_VERIFY(rowOf(QStringLiteral("créé")) >= 0);
        QVERIFY(QFileInfo(m_remote + QStringLiteral("/créé")).isDir());
        // Dossier plein : refusé par le serveur, rien ne disparaît.
        selectRemote(QStringLiteral("sous"));
        m_space->removeSelected(true);
        QTest::qWait(300);
        QVERIFY(QFile::exists(m_remote + QStringLiteral("/sous/fond/x")));
    }

    void modifierSurLeServeur()
    {
        m_space->editRemote(rowOf(QStringLiteral("page é.txt")));
        QTRY_COMPARE(m_window->editorTabs()->count(), 1);
        QVERIFY(m_window->inCode());   // l'éditeur est montré
        EditorTab *editor = m_window->editorTabs()->currentEditor();
        QCOMPARE(editor->text(), QStringLiteral("bonjour"));
        editor->setText(QStringLiteral("corrigé"));
        QVERIFY(m_window->commands()->run(QStringLiteral("core:save")));
        QTRY_COMPARE(read(m_remote + QStringLiteral("/page é.txt")), QByteArray("corrigé"));
        // Rouvert : le même onglet, sans nouvelle réception.
        QVERIFY(m_window->commands()->run(QStringLiteral("app:transfer")));
        QTRY_VERIFY(!m_space->queue()->isActive());
        m_space->editRemote(rowOf(QStringLiteral("page é.txt")));
        QVERIFY(m_window->inCode());
        QCOMPARE(m_window->editorTabs()->count(), 1);
    }

    void effacerPendantUnTransfert()
    {
        // Faux curl : échoue sur « absent », met une seconde pour le reste.
        const QString curl = QStandardPaths::findExecutable(QStringLiteral("curl"));
        const QString script = m_tmp->filePath(QStringLiteral("curl.sh"));
        write(script, "#!/bin/sh\ncase \"$(cat)\" in *absent*) exit 78;; esac\nsleep 1\n");
        QVERIFY(QFile::setPermissions(script, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        CurlCommand::setProgram(script);
        const auto restore = qScopeGuard([&curl] { CurlCommand::setProgram(curl); });
        const QString kept = m_local + QStringLiteral("/absent.txt");
        write(kept, "à moi");
        const RemoteSite site(m_window->config()->servers().first());
        TransferQueue queue;
        queue.download(site, QStringLiteral("/absent.txt"), kept, false);
        queue.download(site, QStringLiteral("/b.txt"), m_local + QStringLiteral("/b.txt"), false);
        QTRY_COMPARE(queue.jobs().at(1).state, TransferQueue::State::Running);
        queue.retryFailed();   // en attente, au-dessus du transfert en cours
        queue.clearFinished();
        queue.download(site, QStringLiteral("/c.txt"), m_local + QStringLiteral("/c.txt"), false);
        QCOMPARE(queue.count(TransferQueue::State::Running), 1);
        QTRY_VERIFY_WITH_TIMEOUT(!queue.isActive(), 10000);
        QCOMPARE(read(kept), QByteArray("à moi"));
        QCOMPARE(queue.count(TransferQueue::State::Failed), 1);
        QCOMPARE(queue.count(TransferQueue::State::Done), 2);
    }

    void changerDeServeurPendantLaConnexion()
    {
        m_space->toggleConnection();
        m_space->toggleConnection();
        QVERIFY(!m_space->isConnected());
        m_space->serverBox()->setCurrentIndex(1);
        QTest::qWait(500);
        QVERIFY(!m_space->isConnected());
        m_space->toggleConnection();
        QTRY_VERIFY(m_space->isConnected());
        QVERIFY(m_space->title().startsWith(QStringLiteral("autre")));
    }

    void renvoiRate()
    {
        m_space->editRemote(rowOf(QStringLiteral("page é.txt")));
        QTRY_COMPARE(m_window->editorTabs()->count(), 1);
        // Un dossier à la place du fichier : le serveur refuse l'envoi.
        const QString remote = m_remote + QStringLiteral("/page é.txt");
        QVERIFY(QFile::remove(remote));
        QVERIFY(QDir().mkdir(remote));
        QSignalSpy messages(m_space, &AppSpace::message);
        m_window->editorTabs()->currentEditor()->setText(QStringLiteral("travail"));
        QVERIFY(m_window->commands()->run(QStringLiteral("core:save")));
        QTRY_COMPARE(m_space->queue()->count(TransferQueue::State::Failed), 1);
        QVERIFY(!messages.isEmpty());
        // Effacé de la file : toujours pas arrivé, quitter le demande.
        m_space->queue()->clearFinished();
        QString question;
        m_space->setConfirm([&question](const QString &q) { question = q; return false; });
        QVERIFY(!m_window->close());
        QVERIFY(question.contains(QStringLiteral("/page é.txt")));
        QVERIFY(QDir().rmdir(remote));
        m_window->editorTabs()->currentEditor()->setText(QStringLiteral("travail 2"));
        QVERIFY(m_window->commands()->run(QStringLiteral("core:save")));
        QTRY_COMPARE(read(remote), QByteArray("travail 2"));
        QTRY_VERIFY(!m_space->queue()->isActive());
        question.clear();
        QVERIFY(m_space->prepareClose());
        QVERIFY(question.isEmpty());
    }

    void enregistrerEnQuittant()
    {
        m_space->editRemote(rowOf(QStringLiteral("page é.txt")));
        QTRY_COMPARE(m_window->editorTabs()->count(), 1);
        m_window->editorTabs()->currentEditor()->setText(QStringLiteral("dernier"));
        m_window->editorTabs()->setCloseAsker([](EditorTab *) { return EditorTabs::CloseChoice::Save; });
        m_space->setConfirm([this](const QString &) { ++m_questions; return false; });
        QVERIFY(!m_window->close());   // l'envoi vient de partir : la fenêtre le dit
        QCOMPARE(m_questions, 1);
        QTRY_COMPARE(read(m_remote + QStringLiteral("/page é.txt")), QByteArray("dernier"));
    }

    void rouvrirRelitLeServeur()
    {
        m_space->editRemote(rowOf(QStringLiteral("page é.txt")));
        QTRY_COMPARE(m_window->editorTabs()->count(), 1);
        QVERIFY(m_window->commands()->run(QStringLiteral("core:close")));
        QTRY_COMPARE(m_window->editorTabs()->count(), 0);
        write(m_remote + QStringLiteral("/page é.txt"), "changé là-bas");
        QVERIFY(m_window->commands()->run(QStringLiteral("app:transfer")));
        QTRY_VERIFY(!m_space->queue()->isActive());
        m_space->editRemote(rowOf(QStringLiteral("page é.txt")));
        QTRY_COMPARE(m_window->editorTabs()->count(), 1);
        QCOMPARE(m_window->editorTabs()->currentEditor()->text(), QStringLiteral("changé là-bas"));
    }

    void grosDossier()
    {
        // Un dossier entier : la liste et les boutons ne sont prévenus qu'une fois.
        const QString dir = m_local + QStringLiteral("/gros");
        QVERIFY(QDir().mkpath(dir));
        for (int i = 0; i < 300; ++i)
            write(dir + QStringLiteral("/%1").arg(i), "x");
        write(dir + QStringLiteral("/a\nb"), "x");
        m_server->stall = true;
        const RemoteSite site(m_window->config()->servers().first());
        TransferQueue queue;
        queue.download(site, QStringLiteral("/page é.txt"), m_local + QStringLiteral("/lent"), false);   // occupe la file
        QSignalSpy changes(&queue, &TransferQueue::changed);
        QSignalSpy inserted(&queue, &QAbstractItemModel::rowsInserted);
        queue.upload(site, dir, QStringLiteral("/gros"));
        QCOMPARE(inserted.size(), 1);
        QCOMPARE(changes.size(), 1);
        QCOMPARE(queue.count(TransferQueue::State::Waiting), 300);
        QCOMPARE(queue.count(TransferQueue::State::Failed), 1);   // nom refusé
        changes.clear();
        queue.cancelAll();
        QCOMPARE(changes.size(), 1);
        QCOMPARE(queue.count(TransferQueue::State::Cancelled), 301);
        QVERIFY(!queue.isActive());
        queue.clearFinished();
        QCOMPARE(queue.rowCount(), 0);
        for (const auto state : {TransferQueue::State::Waiting, TransferQueue::State::Running, TransferQueue::State::Done,
                                 TransferQueue::State::Failed, TransferQueue::State::Cancelled})
            QCOMPARE(queue.count(state), 0);
    }

    void fichierSansFin()
    {
        // Quelques octets annoncés, puis un envoi qui ne s'arrête jamais.
        m_server->endless = true;
        TransferQueue queue;
        const QString local = m_local + QStringLiteral("/petit");
        queue.download(RemoteSite(m_window->config()->servers().first()), QStringLiteral("/page é.txt"), local, false, 7);
        QTRY_VERIFY_WITH_TIMEOUT(!queue.isActive(), 20000);
        QCOMPARE(queue.count(TransferQueue::State::Failed), 1);
        QVERIFY2(queue.jobs().first().error.contains(QStringLiteral("taille annoncée")), qPrintable(queue.jobs().first().error));
        QVERIFY(QDir(m_local).isEmpty());   // rien ne reste
    }

    void filePleine()
    {
        m_server->stall = true;
        const RemoteSite site(m_window->config()->servers().first());
        TransferQueue queue;
        QSignalSpy full(&queue, &TransferQueue::full);
        for (qsizetype i = 0; i < TransferQueue::MaxJobs; ++i)
            queue.download(site, QStringLiteral("/page é.txt"), m_local + QStringLiteral("/x"), false);
        QCOMPARE(full.size(), 0);
        queue.download(site, QStringLiteral("/page é.txt"), m_local + QStringLiteral("/x"), false);
        QCOMPARE(full.size(), 1);
        QCOMPARE(queue.rowCount(), int(TransferQueue::MaxJobs));
        queue.cancelAll();
    }
};

QTEST_MAIN(TestTransfer)
#include "tst_transfer.moc"
