// Passage du cahier entre de vrais processus : rendu, refusé, tenant tué, tenant figé.

#include "notebook/NotebookClaim.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <csignal>
#include <cstdio>
#include <utility>

using Refusal = NotebookClaim::Refusal;

class TestNotebookClaim : public QObject
{
    Q_OBJECT

    QTemporaryDir m_tmp;
    QString m_dir;
    int m_count = 0;

    // Autre processus qui tient le cahier ; mode : « rend » ou « garde ».
    void hold(QProcess &process, const QString &mode)
    {
        process.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--hold"), m_dir, mode});
        QVERIFY(process.waitForReadyRead(5000));
        QCOMPARE(process.readAllStandardOutput(), QByteArray("tenu\n"));
    }
    static void end(QProcess &process)
    {
        process.kill();
        process.waitForFinished();
    }

private Q_SLOTS:
    void init() { m_dir = m_tmp.filePath(QString::number(m_count++)); }

    void rendu()
    {
        QProcess other;
        hold(other, QStringLiteral("rend"));
        NotebookClaim claim;
        QSignalSpy granted(&claim, &NotebookClaim::granted);
        QVERIFY(!claim.acquire(m_dir));
        QVERIFY(claim.isPending());
        QVERIFY(granted.wait(2000));
        QVERIFY(claim.isHeld());
        QCOMPARE(other.state(), QProcess::Running);
        end(other);
        QVERIFY(claim.isHeld());
    }

    void garde()
    {
        QProcess other;
        hold(other, QStringLiteral("garde"));
        NotebookClaim claim;
        QSignalSpy refused(&claim, &NotebookClaim::refused);
        QVERIFY(!claim.acquire(m_dir));
        QVERIFY(refused.wait(2000));
        QCOMPARE(refused.first().first().value<Refusal>(), Refusal::Kept);
        QVERIFY(!claim.isPending() && !claim.isHeld());
        end(other);
    }

    void tue()
    {
        QProcess other;
        hold(other, QStringLiteral("garde"));
        end(other);
        NotebookClaim claim;
        QVERIFY(claim.acquire(m_dir));                 // sans attente ni question
    }

    void fige()
    {
        QProcess other;
        hold(other, QStringLiteral("rend"));
        const pid_t pid = static_cast<pid_t>(other.processId());
        ::kill(pid, SIGSTOP);
        NotebookClaim claim;
        QSignalSpy refused(&claim, &NotebookClaim::refused);
        QVERIFY(!claim.acquire(m_dir));
        QVERIFY(refused.wait(NotebookClaim::AnswerTimeout + 2000));
        QCOMPARE(refused.first().first().value<Refusal>(), Refusal::NoAnswer);
        QVERIFY(claim.force(m_dir));
        // Réveil : la demande restée en attente lui apprend qu'il a perdu le cahier.
        ::kill(pid, SIGCONT);
        QVERIFY(other.waitForReadyRead(3000));
        QCOMPARE(other.readAllStandardOutput(), QByteArray("perdu\n"));
        QVERIFY(claim.isHeld());
        // Son départ ne casse ni le verrou ni la socket du nouveau tenant.
        end(other);
        claim.setYielder([] { return true; });
        NotebookClaim next;
        QSignalSpy granted(&next, &NotebookClaim::granted);
        QVERIFY(!next.acquire(m_dir));
        QVERIFY(granted.wait(2000));
    }

    void repriseAussitotApresAvoirCede()
    {
        // Cédé, puis redemandé avant que la boucle d'événements ait rendu l'ancien verrou : cette
        // libération en retard ne doit pas emporter le nouveau.
        NotebookClaim claim;
        bool first = true;
        claim.setYielder([&] {
            if (std::exchange(first, false))
                QMetaObject::invokeMethod(&claim, [&] { claim.acquire(m_dir); }, Qt::QueuedConnection);
            return true;
        });
        QVERIFY(claim.acquire(m_dir));
        {
            NotebookClaim other;
            other.acquire(m_dir);
            QTRY_VERIFY(!first);
        }   // l'autre renonce
        QCoreApplication::processEvents();
        QTest::qWait(50);
        QVERIFY(claim.isHeld());
    }

    void verrouPiege()
    {
        // Fichier venu d'ailleurs : un nom qui n'est pas le nôtre n'est jamais suivi.
        QVERIFY(QDir().mkpath(m_dir));
        const QString victim = m_tmp.filePath(QStringLiteral("victime"));
        QFile v(victim);
        QVERIFY(v.open(QIODevice::WriteOnly));
        v.close();
        QFile lock(m_dir + QStringLiteral("/lock"));
        QVERIFY(lock.open(QIODevice::WriteOnly));
        lock.write(victim.toUtf8().left(60));
        lock.close();
        NotebookClaim claim;
        QVERIFY(claim.acquire(m_dir));
        QVERIFY(QFile::exists(victim));
        claim.release();
        // Lien symbolique : refusé, la cible n'est pas vidée.
        QVERIFY(QFile::remove(lock.fileName()));
        QVERIFY(QFile::link(victim, lock.fileName()));
        QSignalSpy refused(&claim, &NotebookClaim::refused);
        QVERIFY(!claim.acquire(m_dir));
        QCOMPARE(refused.first().first().value<Refusal>(), Refusal::Error);
    }
};

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    const QStringList args = QCoreApplication::arguments();
    if (args.value(1) != QLatin1String("--hold")) {
        TestNotebookClaim test;
        return QTest::qExec(&test, argc, argv);
    }
    const auto say = [](const char *text) {
        std::puts(text);
        std::fflush(stdout);
    };
    NotebookClaim claim;
    claim.setYielder([&] {
        if (!claim.isHeld())
            say("perdu");
        return args.value(3) == QLatin1String("rend");
    });
    if (!claim.acquire(args.value(2)))
        return 1;
    say("tenu");
    return app.exec();
}

#include "tst_notebookclaim.moc"
