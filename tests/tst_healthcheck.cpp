// Tests de l'état de santé (ik --doctor) : outils, configuration, dossier d'état, rapport.

#include "app/HealthCheck.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <unistd.h>

class TestHealthCheck : public QObject
{
    Q_OBJECT

    static QString write(const QString &path, const QByteArray &content, bool executable = false)
    {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(content) != content.size())
            return {};
        if (executable)
            f.setPermissions(f.permissions() | QFileDevice::ExeOwner);
        return path;
    }

private Q_SLOTS:
    void opencodeRegle()
    {
        QTemporaryDir tmp;
        const QString program = write(tmp.filePath(QStringLiteral("oc")), "#!/bin/sh\necho 2.6.7\n", true);
        const QString config = write(tmp.filePath(QStringLiteral("config.json")),
                                     "{ \"opencode\": { \"program\": \"" + program.toUtf8() + "\" } }");
        bool found = false;
        for (const HealthCheck::Item &item : HealthCheck::run(config, tmp.path()))
            found = found || (item.name == QLatin1String("opencode") && item.ok && item.detail.contains(program));
        QVERIFY(found);
        // Rien n'est écrit.
        const QString absent = tmp.filePath(QStringLiteral("absent.json"));
        HealthCheck::run(absent, tmp.path());
        QVERIFY(!QFile::exists(absent));
    }

    void outils()
    {
        QTemporaryDir tmp;
        auto check = [](const QString &exe) {
            return HealthCheck::tool(QStringLiteral("outil"), exe, QStringLiteral("usage"), QStringLiteral("installer outil"));
        };
        HealthCheck::Item item = check({});
        QVERIFY(!item.ok);
        QCOMPARE(item.fixes, QStringList{QStringLiteral("installer outil")});

        item = check(write(tmp.filePath(QStringLiteral("bon")), "#!/bin/sh\necho outil 1.2.3\n", true));
        QVERIFY(item.ok);
        QVERIFY(item.detail.startsWith(QStringLiteral("1.2.3 ")));
        QVERIFY(item.fixes.isEmpty());

        item = check(write(tmp.filePath(QStringLiteral("casse")), "#!/bin/sh\necho 1.2.3\nexit 1\n", true));
        QVERIFY(!item.ok);
        QVERIFY(item.fixes.first().contains(QStringLiteral("installer outil")));
    }

    void installationDeRuff()
    {
        QCOMPARE(HealthCheck::ruffInstall(true, true), QStringLiteral("uv tool install ruff"));
        QCOMPARE(HealthCheck::ruffInstall(false, true), QStringLiteral("pipx install ruff"));
        QVERIFY(HealthCheck::ruffInstall(false, false).startsWith(QStringLiteral("sudo apt install pipx")));
    }

    void configuration()
    {
        QTemporaryDir tmp;
        const QString path = tmp.filePath(QStringLiteral("config.json"));
        QVERIFY(HealthCheck::config(path).ok);
        QVERIFY(!QFile::exists(path));   // rien n'est créé

        write(path, "{ // vide\n}");
        QVERIFY(HealthCheck::config(path).ok);
        write(path, "{ \"theme\": ");
        QVERIFY(!HealthCheck::config(path).ok);
        write(path, "{ \"theme\": \"inconnu\" }");
        const HealthCheck::Item item = HealthCheck::config(path);
        QVERIFY(!item.ok);
        QCOMPARE(item.fixes.size(), 1);
    }

    void dossierDEtat()
    {
        QTemporaryDir tmp;
        const QString dir = tmp.filePath(QStringLiteral("a/b"));
        QVERIFY(HealthCheck::stateDir(dir).ok);
        QVERIFY(!QFile::exists(dir));
        const QString file = write(tmp.filePath(QStringLiteral("fichier")), "x");
        QVERIFY(!HealthCheck::stateDir(file + QStringLiteral("/b")).ok);
        if (::geteuid() == 0)
            QSKIP("root écrit partout");
        QFile::setPermissions(tmp.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        const bool ok = HealthCheck::stateDir(dir).ok;
        QFile::setPermissions(tmp.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(!ok);
    }

    void rapport()
    {
        QList<HealthCheck::Item> items = {{QStringLiteral("git"), true, QStringLiteral("2.0"), {}}};
        QVERIFY(HealthCheck::allOk(items));
        QVERIFY(HealthCheck::report(items).contains(QStringLiteral("Tout va bien")));
        items << HealthCheck::Item{QStringLiteral("ruff"), false, QStringLiteral("absent"), {QStringLiteral("installer ruff")}};
        QVERIFY(!HealthCheck::allOk(items));
        const QString text = HealthCheck::report(items);
        QVERIFY(text.contains(QStringLiteral("✗ ruff")));
        QVERIFY(text.contains(QStringLiteral("→ installer ruff")));
        QVERIFY(text.contains(QStringLiteral("À régler : 1.")));
    }
};

QTEST_GUILESS_MAIN(TestHealthCheck)
#include "tst_healthcheck.moc"
