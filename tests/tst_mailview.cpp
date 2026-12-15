// Tests de MailView et MailListModel : liste, choix d'un message, changement de dossier,
// erreur, échap, page cachée = connexion fermée, et intégration à la fenêtre (rien avant
// mail:toggle, une seule page à droite, non configuré).

#include "FakeImapServer.h"

#include "app/CommandRegistry.h"
#include "app/KeymapManager.h"
#include "app/MainWindow.h"
#include "app/SearchController.h"
#include "mail/ImapClient.h"
#include "mail/MailListModel.h"
#include "ui/MailView.h"
#include "ui/SearchResultsView.h"

#include <QComboBox>
#include <QFile>
#include <QPlainTextEdit>
#include <QSignalSpy>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeView>

namespace {

MailSettings settingsFor(const FakeImapServer &server)
{
    MailSettings s;
    s.host = QStringLiteral("127.0.0.1");
    s.port = server.port();
    s.user = QStringLiteral("u@example.org");
    s.password = QStringLiteral("secret");
    s.security = QStringLiteral("none");
    return s;
}

} // namespace

class TestMailView : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void modele()
    {
        QCOMPARE(MailListModel::shortFrom(QStringLiteral("\"Dupont, A.\" <a@example.org>")), QStringLiteral("Dupont, A."));
        QCOMPARE(MailListModel::shortFrom(QStringLiteral("<a@example.org>")), QStringLiteral("a@example.org"));
        QCOMPARE(MailListModel::shortFrom(QStringLiteral("a@example.org")), QStringLiteral("a@example.org"));
        MailListModel model;
        model.setMessages({{5, QStringLiteral("<img src=x>"), {}, {}, false}});
        QCOMPARE(model.index(0, MailListModel::SubjectColumn).data().toString(), QStringLiteral("(sans objet)"));
        QVERIFY(model.index(0, MailListModel::DateColumn).data().toString().isEmpty());
        QVERIFY(!model.index(0, 0).data(MailListModel::SeenRole).toBool());
        QVERIFY(!model.index(0, 0).data(MailListModel::TimeRole).toDateTime().isValid());
        QVERIFY(model.index(0, 0).data(Qt::FontRole).value<QFont>().bold());
        QVERIFY(!model.index(0, 0).data(Qt::ToolTipRole).toString().contains("<img"));
        QCOMPARE(model.rowOf(5), 0);
        QCOMPARE(model.rowOf(6), -1);
    }

    void listeEtMessage()
    {
        FakeImapServer server;
        MailView view;
        view.setSettings(settingsFor(server));
        view.show();
        view.open();
        QTRY_COMPARE_WITH_TIMEOUT(view.model()->rowCount(), 2, 5000);
        QCOMPARE(view.folders()->count(), 2);   // sans le conteneur
        QCOMPARE(view.folders()->currentText(), QStringLiteral("INBOX"));
        QVERIFY(view.summary().contains("2 messages"));
        QVERIFY(view.text()->toPlainText().isEmpty());   // rien de lu sans choix

        view.tree()->setCurrentIndex(view.model()->index(0, 0));
        QTRY_VERIFY_WITH_TIMEOUT(view.text()->toPlainText().contains(QStringLiteral("À demain (salle {3}).")), 5000);
        QVERIFY(view.details().contains(QStringLiteral("De : René <rene@example.org>")));
        view.grab();   // dessin des lignes
        QVERIFY(view.text()->isReadOnly());

        // Dossier vide : liste et texte vidés.
        view.folders()->setCurrentIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(view.summary().contains("Aucun message"), 5000);
        QCOMPARE(view.model()->rowCount(), 0);
        QVERIFY(view.text()->toPlainText().isEmpty());
        QVERIFY(view.details().isEmpty());

        // Cachée : connexion fermée, messages oubliés ; rouverte : même dossier.
        view.hide();
        QTRY_COMPARE_WITH_TIMEOUT(server.commands.last(), QByteArray("LOGOUT"), 5000);
        QCOMPARE(view.folders()->count(), 0);
        view.show();
        view.open();
        QTRY_COMPARE_WITH_TIMEOUT(view.folders()->currentText(), QStringLiteral("Envoyés"), 5000);
    }

    void erreurAffichee()
    {
        FakeImapServer server;
        server.loginError = "non";
        MailView view;
        view.setSettings(settingsFor(server));
        view.show();
        view.open();
        QTRY_VERIFY_WITH_TIMEOUT(view.summary().contains("identification"), 5000);
        QVERIFY(!view.summary().contains("secret"));
    }

    void echapFerme()
    {
        MailView view;
        QSignalSpy close(&view, &MailView::closeRequested);
        QTest::keyClick(view.tree(), Qt::Key_Escape);
        QTest::keyClick(view.text(), Qt::Key_Escape);
        QCOMPARE(close.size(), 2);
    }

    void fenetre()
    {
        FakeImapServer server;
        QTemporaryDir dir;
        const QString config = dir.filePath(QStringLiteral("config.json"));
        const auto writeConfig = [&config](const QByteArray &json) {
            QFile f(config);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(json);
            f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        };
        writeConfig("{\"mail\": {\"host\": \"127.0.0.1\", \"port\": " + QByteArray::number(server.port())
                    + ", \"user\": \"u@example.org\", \"password\": \"secret\", \"security\": \"none\"}}");
        MainWindow window(config);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(window.keymap()->shortcuts(QStringLiteral("mail:toggle")),
                 QList<QKeySequence>{QKeySequence(QStringLiteral("Ctrl+Shift+M"))});
        QVERIFY(!window.mailView());
        QCOMPARE(server.connections, 0);   // aucune connexion au démarrage

        QVERIFY(window.commands()->run(QStringLiteral("mail:toggle")));
        MailView *mail = window.mailView();
        QVERIFY(mail && mail->isVisible());
        QTRY_COMPARE_WITH_TIMEOUT(mail->model()->rowCount(), 2, 5000);

        // Une seule page à droite.
        window.search()->showFilePreview();
        QVERIFY(window.searchResults()->isVisible());
        QVERIFY(mail->isHidden());
        QVERIFY(window.commands()->run(QStringLiteral("mail:toggle")));
        QVERIFY(mail->isVisible());
        QVERIFY(window.searchResults()->isHidden());

        QVERIFY(window.commands()->run(QStringLiteral("mail:toggle")));
        QVERIFY(mail->isHidden());
    }

    void nonConfigure()
    {
        QTemporaryDir dir;
        MainWindow window(dir.filePath(QStringLiteral("config.json")));
        QVERIFY(window.commands()->run(QStringLiteral("mail:toggle")));
        QVERIFY(!window.mailView());
        QVERIFY(window.statusBar()->currentMessage().contains("config.json"));
    }
};

QTEST_MAIN(TestMailView)
#include "tst_mailview.moc"
