#include "git/GitSafety.h"

#include <QHash>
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

std::optional<QList<GitSafety::Setting>> GitSafety::filterSettings(const QByteArray &listing)
{
    // Enregistrements : portée \0 clé \n valeur \0 (clé : filter.<nom>.<propriété>,
    // le nom pouvant être vide, ou contenir des points et des « = »).
    static const QHash<QByteArray, QString> programs = {
        {"gpg.program", QStringLiteral("gpg")},
        {"gpg.openpgp.program", QStringLiteral("gpg")},
        {"gpg.x509.program", QStringLiteral("gpgsm")},
        {"gpg.ssh.program", QStringLiteral("ssh-keygen")},
        {"gpg.ssh.defaultkeycommand", QString()},
    };
    QList<Setting> settings;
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
        if (programs.contains(key)) {
            settings << Setting{QString::fromLatin1(key), programs.value(key)};
            continue;
        }
        const bool hook = key.startsWith("hook.") && dot > 4;
        const bool filter = key.startsWith("filter.") && dot > 6;
        if (!hook && !filter)
            continue;
        // Nom qui n'est pas de l'UTF-8 : c'est un autre nom qui serait neutralisé.
        if (QString::fromUtf8(key).toUtf8() != key)
            return std::nullopt;
        if (hook) {
            settings << Setting{QString::fromUtf8(key.left(dot)) + QStringLiteral(".enabled"), QStringLiteral("false")};
            continue;
        }
        const QString name = QString::fromUtf8(key.mid(7, dot - 7));
        if (!seen.contains(name)) {
            seen.insert(name);
            names << name;
        }
    }
    // Valeur vide : git n'exécute pas le filtre ; required=false : pas d'échec pour autant.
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
    // Objet manquant d'un clone partiel : git irait le chercher seul, avec le programme nommé
    // par le dépôt (remote.<nom>.uploadpack, core.sshCommand…). Deux verrous : le premier
    // n'existe que depuis git 2.45 ; le second l'emporte sur protocol.*.allow du dépôt.
    env.insert(QStringLiteral("GIT_NO_LAZY_FETCH"), QStringLiteral("1"));
    env.insert(QStringLiteral("GIT_ALLOW_PROTOCOL"), QStringLiteral("none"));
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

QStringList GitSafety::configArguments()
{
    return {QStringLiteral("config"), QStringLiteral("-z"), QStringLiteral("--show-scope"),
            QStringLiteral("--get-regexp"), QStringLiteral("^(filter|gpg|hook)\\.")};
}
