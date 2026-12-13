// Tests du choix de la branche (clic sur la branche de la barre d'état) : éléments
// (actuelle en tête et marquée, distantes), ligne « Créer la branche… » selon la saisie,
// changement et création sur un vrai dépôt, clic sur l'indicateur dans la fenêtre.
// Sautés sans git.

#include "app/CommandRegistry.h"
#include "app/MainWindow.h"
#include "git/GitRepository.h"
#include "ui/BranchSelector.h"
#include "ui/FuzzyItemDelegate.h"
#include "ui/GitBranchIndicator.h"

#include <QLineEdit>
#include <QListView>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

bool git(const QString &dir, const QStringList &args, QByteArray *out = nullptr)
{
    QProcess p;
    p.setWorkingDirectory(dir);
    p.start(QStringLiteral("git"), QStringList{QStringLiteral("-c"), QStringLiteral("user.name=Test"),
                                               QStringLiteral("-c"), QStringLiteral("user.email=test@example.invalid")}
                                       + args);
    const bool ok = p.waitForFinished(10000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
    if (out)
        *out = p.readAllStandardOutput().trimmed();
    return ok;
}

QString currentBranch(const QString &dir)
{
    QByteArray out;
    git(dir, {QStringLiteral("branch"), QStringLiteral("--show-current")}, &out);
    return QString::fromUtf8(out);
}

QString shortcutOf(const FuzzyPopup *popup, int row)
{
    return popup->list()->model()->index(row, 0).data(FuzzyItemDelegate::ShortcutRole).toString();
}

// Dépôt avec main (actuelle), dev et zeta.
bool makeRepo(const QString &dir)
{
    return git(dir, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")})
           && git(dir, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("--allow-empty"),
                        QStringLiteral("-m"), QStringLiteral("un")})
           && git(dir, {QStringLiteral("branch"), QStringLiteral("dev")})
           && git(dir, {QStringLiteral("branch"), QStringLiteral("zeta")});
}

} // namespace

class TestBranchSelector : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_config;

private Q_SLOTS:
    void initTestCase()
    {
        qputenv("GIT_CONFIG_GLOBAL", "/dev/null");
        qputenv("GIT_CONFIG_NOSYSTEM", "1");
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
    }

    void elementsEtCreation()
    {
        QTemporaryDir tmp;
        QVERIFY(makeRepo(tmp.path()));
        QWidget window;
        window.resize(800, 600);
        window.show();
        BranchSelector selector(&window);
        QSignalSpy listed(selector.git(), &GitBranches::listed);
        selector.toggle(tmp.path());
        QVERIFY(selector.isOpen());
        QVERIFY(listed.wait(10000));
        QCOMPARE(selector.rowCount(), 3);
        QCOMPARE(selector.rowText(0), QStringLiteral("main"));   // actuelle en tête
        QCOMPARE(shortcutOf(&selector, 0), QStringLiteral("actuelle"));
        QCOMPARE(shortcutOf(&selector, 1), QString());
        QCOMPARE(selector.createItem(), -1);

        // Nom existant : pas de création proposée.
        selector.field()->setText(QStringLiteral("dev"));
        QCOMPARE(selector.createItem(), -1);
        QCOMPARE(selector.rowText(0), QStringLiteral("dev"));

        // Nouveau nom : ligne de création, en dernier.
        selector.field()->setText(QStringLiteral("de"));
        QVERIFY(selector.createItem() >= 0);
        QCOMPARE(selector.rowText(selector.rowCount() - 1), QStringLiteral("Créer la branche « de »"));
        QCOMPARE(selector.rowText(0), QStringLiteral("dev"));

        // Choisir dev : branche changée.
        selector.field()->setText(QStringLiteral("dev"));
        QSignalSpy switched(&selector, &BranchSelector::switched);
        QSignalSpy message(&selector, &BranchSelector::message);
        selector.acceptCurrent();
        QVERIFY(!selector.isOpen());
        QVERIFY(switched.wait(10000));
        QCOMPARE(currentBranch(tmp.path()), QStringLiteral("dev"));
        QCOMPARE(message.last().at(0).toString(), QStringLiteral("Branche dev"));

        // Créer une branche depuis la saisie.
        selector.toggle(tmp.path());
        QVERIFY(listed.wait(10000));
        QCOMPARE(selector.rowText(0), QStringLiteral("dev"));
        selector.field()->setText(QStringLiteral("nouvelle"));
        QCOMPARE(selector.rowCount(), 1);
        selector.acceptCurrent();
        QVERIFY(switched.wait(10000));
        QCOMPARE(currentBranch(tmp.path()), QStringLiteral("nouvelle"));

        // Erreur de git : message, pas de switched.
        selector.toggle(tmp.path());
        QVERIFY(listed.wait(10000));
        selector.field()->setText(QStringLiteral("nom invalide"));
        selector.acceptCurrent();
        QVERIFY(message.wait(10000));
        QVERIFY(message.last().at(0).toString().startsWith(QStringLiteral("Branche non changée : ")));
        QCOMPARE(switched.count(), 2);
        QCOMPARE(currentBranch(tmp.path()), QStringLiteral("nouvelle"));
    }

    void clicSurLaBranche()
    {
        QTemporaryDir tmp;
        QVERIFY(makeRepo(tmp.path()));
        MainWindow w(m_config.filePath(QStringLiteral("config.json")));
        w.resize(900, 600);
        w.show();
        w.openProject(tmp.path());
        GitBranchIndicator *indicator = w.gitIndicator();
        QTRY_VERIFY_WITH_TIMEOUT(indicator->isVisible(), 10000);
        QVERIFY(indicator->isClickable());
        QTest::mouseClick(indicator, Qt::LeftButton);
        BranchSelector *selector = w.branchSelector();
        QVERIFY(selector);
        QVERIFY(selector->isOpen());
        QTRY_COMPARE_WITH_TIMEOUT(selector->rowCount(), 3, 10000);
        // La commande ferme la popup ouverte.
        QVERIFY(w.commands()->run(QStringLiteral("git:switch-branch")));
        QVERIFY(!selector->isOpen());
    }
};

QTEST_MAIN(TestBranchSelector)
#include "tst_branchselector.moc"
