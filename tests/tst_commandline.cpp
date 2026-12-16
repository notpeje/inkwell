// Tests de l'interprétation de la ligne de commande (ik, ik <dossier>, ik <fichiers>).

#include "app/CommandLine.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

class TestCommandLine : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void sansArgument()
    {
        const OpenRequest req = parseOpenRequest({});
        QVERIFY(req.projectDir.isEmpty());
        QVERIFY(req.files.isEmpty());
    }

    void sansArgumentRepertoireCourant()
    {
        QTemporaryDir tmp;
        const OpenRequest req = parseOpenRequest({}, tmp.path());
        QCOMPARE(req.projectDir, QDir(tmp.path()).absolutePath());
        QVERIFY(req.files.isEmpty());
    }

    void sansArgumentDossierPersonnelOuRacine()
    {
        // Lancement depuis le menu du bureau : pas de projet.
        QVERIFY(parseOpenRequest({}, QDir::homePath()).projectDir.isEmpty());
        QVERIFY(parseOpenRequest({}, QDir::rootPath()).projectDir.isEmpty());
    }

    void argumentsIgnorentRepertoireCourant()
    {
        QTemporaryDir cwd, tmp;
        const OpenRequest req = parseOpenRequest({tmp.path()}, cwd.path());
        QCOMPARE(req.projectDir, QDir(tmp.path()).absolutePath());
    }

    void dossierSeul()
    {
        QTemporaryDir tmp;
        const OpenRequest req = parseOpenRequest({tmp.path()});
        QCOMPARE(req.projectDir, QDir(tmp.path()).absolutePath());
        QVERIFY(req.files.isEmpty());
    }

    void fichiersDonnentLeProjet()
    {
        QTemporaryDir tmp;
        const QString a = tmp.filePath(QStringLiteral("a.cpp"));
        const QString b = tmp.filePath(QStringLiteral("nouveau.txt"));   // n'existe pas
        QFile f(a);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.close();
        const OpenRequest req = parseOpenRequest({a, b});
        QCOMPARE(req.projectDir, QDir(tmp.path()).absolutePath());
        QCOMPARE(req.files.size(), 2);
        QCOMPARE(req.files.at(1), QFileInfo(b).absoluteFilePath());
    }

    void fichierEtLigne()
    {
        QTemporaryDir tmp;
        auto create = [&tmp](const char *name) {
            QFile f(tmp.filePath(QString::fromLatin1(name)));
            return f.open(QIODevice::WriteOnly) ? f.fileName() : QString();
        };
        const QString a = create("a.py");
        const QString odd = create("b.py:3");
        OpenRequest req = parseOpenRequest({a + QStringLiteral(":42")});
        QCOMPARE(req.files, QStringList{a});
        QCOMPARE(req.positions.value(a), (std::pair{42, 1}));
        QCOMPARE(req.projectDir, QDir(tmp.path()).absolutePath());
        req = parseOpenRequest({a + QStringLiteral(":42:7"), odd, a + QStringLiteral(".txt:5")});
        QCOMPARE(req.positions.value(a), (std::pair{42, 7}));
        QCOMPARE(req.files.at(1), odd);                              // existe sous ce nom
        QCOMPARE(req.files.at(2), a + QStringLiteral(".txt:5"));     // a.py.txt n'existe pas
        QCOMPARE(req.positions.size(), 1);
    }

    void premierDossierGagne()
    {
        QTemporaryDir t1, t2;
        const OpenRequest req = parseOpenRequest({t1.path(), t2.path()});
        QCOMPARE(req.projectDir, QDir(t1.path()).absolutePath());
    }
};

QTEST_GUILESS_MAIN(TestCommandLine)
#include "tst_commandline.moc"
