#include "git/GitSafety.h"

#include "git/GitRepository.h"

#include <QProcess>
#include <QSet>

QStringList GitSafety::baseOptions()
{
    // core.fsmonitor : commande lancée par status, ls-files… ; core.hooksPath vers un
    // dossier vide : ni hooks du dépôt (post-checkout lors d'un switch) ni autres ;
    // submodule.recurse : un switch ne touche pas aux sous-modules, même si l'utilisateur
    // l'a demandé dans sa config.
    return {QStringLiteral("-c"), QStringLiteral("core.fsmonitor=false"),
            QStringLiteral("-c"), QStringLiteral("core.hooksPath=/dev/null"),
            QStringLiteral("-c"), QStringLiteral("submodule.recurse=false")};
}

QList<GitSafety::Setting> GitSafety::filterSettings(const QByteArray &listing)
{
    // Enregistrements : portée \0 clé \n valeur \0 (clé : filter.<nom>.<propriété>,
    // le nom pouvant contenir des points et des « = »).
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
    QList<Setting> settings;
    for (const QString &name : std::as_const(names)) {
        const QString prefix = QStringLiteral("filter.") + name + QLatin1Char('.');
        settings << Setting{prefix + QStringLiteral("clean"), QString()}
                 << Setting{prefix + QStringLiteral("smudge"), QString()}
                 << Setting{prefix + QStringLiteral("process"), QString()}
                 << Setting{prefix + QStringLiteral("required"), QStringLiteral("false")};
    }
    return settings;
}

QProcessEnvironment GitSafety::environment(QProcessEnvironment env, const QList<Setting> &settings)
{
    if (settings.isEmpty())
        return env;
    // Réglages déjà passés ainsi par l'utilisateur : gardés, les nôtres viennent après
    // (donc l'emportent). Compte illisible : git le refuserait, on le remplace.
    bool ok = false;
    int count = env.value(QStringLiteral("GIT_CONFIG_COUNT")).toInt(&ok);
    if (!ok || count < 0)
        count = 0;
    for (const Setting &setting : settings) {
        env.insert(QStringLiteral("GIT_CONFIG_KEY_%1").arg(count), setting.first);
        env.insert(QStringLiteral("GIT_CONFIG_VALUE_%1").arg(count), setting.second);
        ++count;
    }
    env.insert(QStringLiteral("GIT_CONFIG_COUNT"), QString::number(count));
    return env;
}

void GitSafety::start(QProcess *process, const QString &dir, const QStringList &args)
{
    const QString program = GitRepository::gitProgram();
    QList<Setting> settings;
    if (!program.isEmpty() && !dir.isEmpty()) {
        // Lire la config n'exécute rien. Sortie 1 : aucun filtre.
        QProcess config;
        config.setWorkingDirectory(dir);
        config.start(program, {QStringLiteral("config"), QStringLiteral("-z"), QStringLiteral("--show-scope"),
                               QStringLiteral("--get-regexp"), QStringLiteral("^filter\\.")});
        if (config.waitForFinished(2000) && config.exitStatus() == QProcess::NormalExit
            && config.exitCode() == 0)
            settings = filterSettings(config.readAllStandardOutput());
    }
    process->setWorkingDirectory(dir);
    process->setProcessEnvironment(environment(QProcessEnvironment::systemEnvironment(), settings));
    process->start(program, baseOptions() + args);
}
