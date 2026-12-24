#include "app/HealthCheck.h"

#include "config/Config.h"
#include "git/GitRepository.h"
#include "opencode/AgentRuns.h"
#include "lint/LintTool.h"

#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

namespace {

constexpr int VersionTimeout = 5000;   // ms

// Programme du PATH ou de ~/.local/bin, où s'installe uv.
bool isInstalled(const QString &program)
{
    return !QStandardPaths::findExecutable(program).isEmpty()
        || !QStandardPaths::findExecutable(program, {QDir::homePath() + QStringLiteral("/.local/bin")}).isEmpty();
}

// Numéro de version annoncé par un programme ; vide s'il ne répond pas correctement.
QString versionOf(const QString &executable)
{
    QProcess process;
    process.setWorkingDirectory(QDir::rootPath());   // aucun projet ne doit influer
    process.start(executable, {QStringLiteral("--version")}, QIODevice::ReadOnly);
    if (!process.waitForFinished(VersionTimeout)) {
        process.kill();
        process.waitForFinished(VersionTimeout);
        return {};
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return {};
    static const QRegularExpression number(QStringLiteral("\\d+(\\.\\d+)+"));
    return number.match(QString::fromUtf8(process.readAllStandardOutput())).captured();
}

} // namespace

QList<HealthCheck::Item> HealthCheck::run(const QString &configPath, const QString &stateDirPath)
{
    Config settings(configPath);
    if (QFileInfo::exists(configPath))   // load() la créerait
        settings.load();
    const bool svg = QImageReader::supportedImageFormats().contains("svg");
    const QString svgInstall = QStringLiteral("sudo apt install qt6-svg-plugins");
    return {
        config(configPath),
        stateDir(stateDirPath),
        tool(QStringLiteral("git"), GitRepository::gitProgram(),
             QStringLiteral("branche, graphe et changements"), QStringLiteral("sudo apt install git")),
        tool(QStringLiteral("opencode"), AgentRuns::findProgram(settings.agents().program),
             QStringLiteral("agents"), QStringLiteral("voir https://opencode.ai")),
        tool(QStringLiteral("shellcheck"), LintTool::executable(LintTool::Id::ShellCheck),
             QStringLiteral("erreurs soulignées en Bash"), QStringLiteral("sudo apt install shellcheck")),
        tool(QStringLiteral("ruff"), LintTool::executable(LintTool::Id::Ruff),
             QStringLiteral("erreurs soulignées en Python"),
             ruffInstall(isInstalled(QStringLiteral("uv")), isInstalled(QStringLiteral("pipx")))),
        tool(QStringLiteral("gpg"), QStandardPaths::findExecutable(QStringLiteral("gpg")),
             QStringLiteral("export chiffré du cahier"), QStringLiteral("sudo apt install gnupg")),
        Item{QStringLiteral("icônes SVG"), svg,
             svg ? QStringLiteral("prises en charge") : QStringLiteral("absentes (icône d'Inkwell)"),
             svg ? QStringList() : QStringList{svgInstall}},
    };
}

HealthCheck::Item HealthCheck::config(const QString &path)
{
    Item item{QStringLiteral("configuration"), true, path, {}};
    if (!QFileInfo::exists(path)) {
        item.detail = QStringLiteral("pas encore créée, valeurs par défaut");
        return item;
    }
    Config config(path);
    if (!config.load()) {
        item.ok = false;
        item.detail = config.lastError();
        item.fixes = {QStringLiteral("corriger ") + path};
    } else if (!config.warnings().isEmpty()) {
        item.ok = false;
        item.detail = QStringLiteral("réglages ignorés dans ") + path;
        item.fixes = config.warnings();
    }
    return item;
}

HealthCheck::Item HealthCheck::stateDir(const QString &dir)
{
    // Dossier pas encore créé : c'est le premier parent existant qui compte.
    QFileInfo info(dir);
    while (!info.exists() && !info.isRoot())
        info.setFile(info.absolutePath());
    const bool ok = info.isDir() && info.isWritable() && info.isExecutable();
    return {QStringLiteral("session et secours"), ok,
            ok ? dir : QStringLiteral("écriture impossible dans ") + info.absoluteFilePath(),
            ok ? QStringList() : QStringList{QStringLiteral("rendre ce dossier inscriptible")}};
}

HealthCheck::Item HealthCheck::tool(const QString &name, const QString &executable, const QString &purpose,
                                    const QString &install)
{
    if (executable.isEmpty())
        return {name, false, QStringLiteral("absent (%1)").arg(purpose), {install}};
    const QString version = versionOf(executable);
    if (version.isEmpty())
        return {name, false, QStringLiteral("%1 ne répond pas (%2)").arg(executable, purpose),
                {QStringLiteral("le réinstaller : ") + install}};
    return {name, true, QStringLiteral("%1 (%2)").arg(version, executable), {}};
}

QString HealthCheck::ruffInstall(bool hasUv, bool hasPipx)
{
    if (hasUv)
        return QStringLiteral("uv tool install ruff");
    const QString pipx = QStringLiteral("pipx install ruff");
    return hasPipx ? pipx : QStringLiteral("sudo apt install pipx && ") + pipx;
}

bool HealthCheck::allOk(const QList<Item> &items)
{
    return std::all_of(items.begin(), items.end(), [](const Item &item) { return item.ok; });
}

QString HealthCheck::report(const QList<Item> &items)
{
    qsizetype width = 0;
    for (const Item &item : items)
        width = std::max(width, item.name.size());

    QString text = QStringLiteral("Inkwell " IK_VERSION "\n\n");
    for (const Item &item : items) {
        text += (item.ok ? QStringLiteral("  ✓ ") : QStringLiteral("  ✗ ")) + item.name.leftJustified(width + 2)
            + item.detail + QLatin1Char('\n');
        for (const QString &fix : item.fixes)
            text += QStringLiteral("      → ") + fix + QLatin1Char('\n');
    }
    const auto problems = std::count_if(items.begin(), items.end(), [](const Item &item) { return !item.ok; });
    text += QLatin1Char('\n');
    if (problems == 0)
        text += QStringLiteral("Tout va bien.\n");
    else
        text += QStringLiteral("À régler : %1.\n").arg(problems);
    return text;
}
