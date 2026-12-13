#include "git/GitSafety.h"

#include "git/GitRepository.h"

#include <QProcess>
#include <QSet>

QStringList GitSafety::baseOptions()
{
    // core.fsmonitor : commande lancée par status, ls-files… ; core.hooksPath vers un
    // dossier vide : ni hooks du dépôt (post-checkout lors d'un switch) ni autres.
    return {QStringLiteral("-c"), QStringLiteral("core.fsmonitor=false"),
            QStringLiteral("-c"), QStringLiteral("core.hooksPath=/dev/null")};
}

QStringList GitSafety::filterOptions(const QByteArray &listing)
{
    // Enregistrements : portée \0 clé \n valeur \0 (clé : filter.<nom>.<propriété>,
    // le nom pouvant contenir des points).
    QStringList names;
    QSet<QString> seen;
    const QList<QByteArray> fields = listing.split('\0');
    for (qsizetype i = 0; i + 1 < fields.size(); i += 2) {
        const QByteArray &scope = fields.at(i);
        if (scope != "local" && scope != "worktree")
            continue;
        const QByteArray &entry = fields.at(i + 1);
        const QByteArray key = entry.left(entry.indexOf('\n'));
        const qsizetype dot = key.lastIndexOf('.');
        if (!key.startsWith("filter.") || dot <= 7)
            continue;
        const QString name = QString::fromUtf8(key.mid(7, dot - 7));
        if (!seen.contains(name)) {
            seen.insert(name);
            names << name;
        }
    }
    // Valeur vide : git n'exécute pas le filtre ; required=false : pas d'échec pour autant.
    QStringList options;
    for (const QString &name : std::as_const(names)) {
        for (const char *property : {"clean=", "smudge=", "process=", "required=false"}) {
            options << QStringLiteral("-c")
                    << QStringLiteral("filter.") + name + QLatin1Char('.') + QLatin1String(property);
        }
    }
    return options;
}

QStringList GitSafety::options(const QString &dir)
{
    QStringList options = baseOptions();
    const QString program = GitRepository::gitProgram();
    if (program.isEmpty() || dir.isEmpty())
        return options;
    // Lire la config n'exécute rien. Sortie 1 : aucun filtre.
    QProcess process;
    process.setWorkingDirectory(dir);
    process.start(program, {QStringLiteral("config"), QStringLiteral("-z"), QStringLiteral("--show-scope"),
                            QStringLiteral("--get-regexp"), QStringLiteral("^filter\\.")});
    if (process.waitForFinished(2000) && process.exitStatus() == QProcess::NormalExit
        && process.exitCode() == 0)
        options += filterOptions(process.readAllStandardOutput());
    return options;
}
