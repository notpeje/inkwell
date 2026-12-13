// Tests de GitStatusProxy : codes XY → état affiché, puis un vrai dépôt dans un dossier
// temporaire (fichier modifié, nouveau, dossier non suivi, dossier ignoré, couleur des
// dossiers parents, projet dans un sous-dossier ou ouvert par un lien), la couleur dans
// l'arborescence et le signal dataChanged quand l'état change. Sautés sans git.

#include "editor/Theme.h"
#include "git/GitRepository.h"
#include "project/FileTree.h"
#include "project/GitStatusProxy.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

using Kind = GitStatusProxy::Kind;
using FileStatus = GitRepository::FileStatus;

bool git(const QString &dir, const QStringList &args)
{
    QProcess p;
    p.setWorkingDirectory(dir);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("GIT_CONFIG_GLOBAL"), QStringLiteral("/dev/null"));
    env.insert(QStringLiteral("GIT_CONFIG_NOSYSTEM"), QStringLiteral("1"));
    p.setProcessEnvironment(env);
    p.start(QStringLiteral("git"), QStringList{QStringLiteral("-c"), QStringLiteral("user.name=Test"),
                                               QStringLiteral("-c"), QStringLiteral("user.email=test@example.invalid")}
                                       + args);
    return p.waitForFinished(10000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

void writeFile(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

// Dépôt : src/a.cpp et src/deep/b.txt suivis ; puis a.cpp modifié, src/deep/c.txt ajouté
// à l'index, neuf/ non suivi, build/ ignoré.
QString makeRepository(const QTemporaryDir &tmp)
{
    const QString dir = QDir(tmp.path()).canonicalPath();
    if (!git(dir, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"), QStringLiteral("main")}))
        return {};
    writeFile(dir + QStringLiteral("/src/a.cpp"), "int a;\n");
    writeFile(dir + QStringLiteral("/src/deep/b.txt"), "b\n");
    writeFile(dir + QStringLiteral("/.gitignore"), "build/\n");
    if (!git(dir, {QStringLiteral("add"), QStringLiteral(".")})
        || !git(dir, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-m"), QStringLiteral("un")}))
        return {};
    writeFile(dir + QStringLiteral("/src/a.cpp"), "int b;\n");
    writeFile(dir + QStringLiteral("/src/deep/c.txt"), "c\n");
    writeFile(dir + QStringLiteral("/neuf/x.txt"), "x\n");
    writeFile(dir + QStringLiteral("/build/out.o"), "o\n");
    if (!git(dir, {QStringLiteral("add"), QStringLiteral("src/deep/c.txt")}))
        return {};
    return dir;
}

} // namespace

class TestGitStatusProxy : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void codes()
    {
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'.', 'M'}), Kind::Modified);
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'M', '.'}), Kind::Modified);
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'.', 'D'}), Kind::Modified);
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'A', '.'}), Kind::Added);
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'A', 'M'}), Kind::Added);
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'R', '.'}), Kind::Added);
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'?', '?'}), Kind::Added);
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'!', '!'}), Kind::Ignored);
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'U', 'U'}), Kind::Conflict);
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'A', 'A'}), Kind::Conflict);
        QCOMPARE(GitStatusProxy::kindFor(FileStatus{'D', 'U'}), Kind::Conflict);
    }

    void etatsDuDepot()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir tmp;
        const QString dir = makeRepository(tmp);
        QVERIFY(!dir.isEmpty());

        GitRepository repo;
        GitStatusProxy proxy;
        proxy.setRepository(&repo);
        repo.setRoot(dir);
        QTRY_VERIFY(repo.hasStatus());

        auto kind = [&](const char *rel) { return proxy.kindOf(dir + QLatin1Char('/') + QLatin1String(rel)); };
        QCOMPARE(kind("src/a.cpp"), Kind::Modified);
        QCOMPARE(kind("src/deep/c.txt"), Kind::Added);
        QCOMPARE(kind("src/deep/b.txt"), Kind::None);
        // Dossiers : la couleur la plus forte de leur contenu.
        QCOMPARE(kind("src/deep"), Kind::Added);
        QCOMPARE(kind("src"), Kind::Modified);
        // Dossier non suivi : lui et tout son contenu.
        QCOMPARE(kind("neuf"), Kind::Added);
        QCOMPARE(kind("neuf/x.txt"), Kind::Added);
        // Dossier ignoré : grisé avec son contenu, sans colorer la racine.
        QCOMPARE(kind("build"), Kind::Ignored);
        QCOMPARE(kind("build/out.o"), Kind::Ignored);
        QCOMPARE(kind(".gitignore"), Kind::None);
        QCOMPARE(proxy.kindOf(dir), Kind::None);

        // Tout redevient normal après le commit.
        QVERIFY(git(dir, {QStringLiteral("add"), QStringLiteral("src"), QStringLiteral("neuf")}));
        QVERIFY(git(dir, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-m"), QStringLiteral("deux")}));
        repo.refresh();
        QTRY_COMPARE(kind("src"), Kind::None);
        QCOMPARE(kind("src/a.cpp"), Kind::None);
        QCOMPARE(kind("neuf/x.txt"), Kind::None);
        QCOMPARE(kind("build/out.o"), Kind::Ignored);
    }

    void projetParUnLien()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir tmp;
        const QString dir = makeRepository(tmp);
        QVERIFY(!dir.isEmpty());
        QTemporaryDir links;
        const QString link = links.filePath(QStringLiteral("lien"));
        QVERIFY(QFile::link(dir, link));

        // Le projet est src/, vu à travers le lien ; git donne la racine réelle.
        GitRepository repo;
        GitStatusProxy proxy;
        proxy.setRepository(&repo);
        proxy.setRootPath(link + QStringLiteral("/src"));
        repo.setRoot(link + QStringLiteral("/src"));
        QTRY_VERIFY(repo.hasStatus());
        QCOMPARE(proxy.kindOf(link + QStringLiteral("/src/a.cpp")), Kind::Modified);
        QCOMPARE(proxy.kindOf(link + QStringLiteral("/src/deep")), Kind::Added);
    }

    void couleursDansLArbre()
    {
        if (GitRepository::gitProgram().isEmpty())
            QSKIP("git absent");
        QTemporaryDir tmp;
        const QString dir = makeRepository(tmp);
        QVERIFY(!dir.isEmpty());

        const Theme theme = Theme::dark();
        FileTree tree;
        tree.setTheme(theme);
        tree.setRootPath(dir);
        tree.resize(300, 400);
        tree.show();
        QVERIFY(QTest::qWaitForWindowExposed(&tree));
        QTRY_VERIFY(tree.indexOf(dir + QStringLiteral("/src")).isValid());
        const QModelIndex src = tree.indexOf(dir + QStringLiteral("/src"));
        tree.expand(src);
        QTRY_VERIFY(tree.indexOf(dir + QStringLiteral("/src/a.cpp")).isValid());
        const QModelIndex a = tree.indexOf(dir + QStringLiteral("/src/a.cpp"));
        QVERIFY(!a.data(Qt::ForegroundRole).isValid());

        GitRepository repo;
        QSignalSpy changed(tree.gitStatus(), &QAbstractItemModel::dataChanged);
        tree.setGitRepository(&repo);
        repo.setRoot(dir);
        QTRY_COMPARE(a.data(Qt::ForegroundRole).value<QColor>(), theme.gitModified);
        QCOMPARE(src.data(Qt::ForegroundRole).value<QColor>(), theme.gitModified);
        QCOMPARE(tree.indexOf(dir + QStringLiteral("/build")).data(Qt::ForegroundRole).value<QColor>(), theme.gitIgnored);
        QCOMPARE(tree.indexOf(dir + QStringLiteral("/neuf")).data(Qt::ForegroundRole).value<QColor>(), theme.gitAdded);
        QVERIFY(!tree.indexOf(dir + QStringLiteral("/.gitignore")).data(Qt::ForegroundRole).isValid());
        // Signalées : seulement les lignes chargées qui prennent une couleur.
        QStringList signaled;
        for (const QList<QVariant> &args : changed)
            signaled << tree.filePath(args.at(0).toModelIndex()).mid(dir.size() + 1);
        signaled.sort();
        QCOMPARE(signaled, (QStringList{QStringLiteral("build"), QStringLiteral("neuf"), QStringLiteral("src"),
                                        QStringLiteral("src/a.cpp"), QStringLiteral("src/deep")}));

        // Thème clair : les couleurs suivent.
        const Theme light = Theme::light();
        tree.setTheme(light);
        QCOMPARE(a.data(Qt::ForegroundRole).value<QColor>(), light.gitModified);

        // Retour à l'état propre : a.cpp seul change de couleur dans src.
        changed.clear();
        QVERIFY(git(dir, {QStringLiteral("checkout"), QStringLiteral("--"), QStringLiteral("src/a.cpp")}));
        repo.refresh();
        QTRY_VERIFY(!a.data(Qt::ForegroundRole).isValid());
        QCOMPARE(src.data(Qt::ForegroundRole).value<QColor>(), light.gitAdded);   // c.txt reste ajouté
        QVERIFY(changed.count() >= 2);
    }
};

QTEST_MAIN(TestGitStatusProxy)
#include "tst_gitstatusproxy.moc"
