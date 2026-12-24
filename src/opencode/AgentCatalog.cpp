#include "opencode/AgentCatalog.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#include <algorithm>

namespace {

using Entry = AgentCatalog::Entry;
using Kind = AgentCatalog::Kind;

// Dossiers au pluriel (V2) puis au singulier (V1), encore lus par opencode.
const QStringList AgentDirs = {QStringLiteral("agents"), QStringLiteral("agent")};
const QStringList CommandDirs = {QStringLiteral("commands"), QStringLiteral("command")};
const QStringList SkillDirs = {QStringLiteral("skills"), QStringLiteral("skill")};

QString baseDir(const QString &project, const QString &globalDir)
{
    return project.isEmpty() ? globalDir : QDir(project).filePath(QStringLiteral(".opencode"));
}

// Un nom venu d'un dépôt ne doit ni couper une ligne, ni s'afficher à l'envers.
bool isPlainName(const QString &name)
{
    return std::none_of(name.cbegin(), name.cend(), [](QChar c) {
        return c.category() == QChar::Other_Control || c.category() == QChar::Other_Format;
    });
}

QString header(const QString &path)
{
    QFile file(path);
    if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly))   // ni tube nommé, ni périphérique
        return {};
    return QString::fromUtf8(file.read(AgentCatalog::MaxHeader)).remove(QLatin1Char('\r'));
}

QList<Entry> readDirs(const QString &base, const QStringList &names, Kind kind, const QString &project)
{
    QList<Entry> entries;
    for (const QString &name : names) {
        const QDir dir(QDir(base).filePath(name));
        const QString pattern = kind == Kind::Skill ? QStringLiteral("SKILL.md") : QStringLiteral("*.md");
        QDirIterator it(dir.path(), {pattern}, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        for (int read = 0; it.hasNext() && read < AgentCatalog::MaxFiles; ++read) {
            Entry entry;
            entry.kind = kind;
            entry.path = it.next();
            entry.project = project;
            entry.file = QFileInfo(entry.path).canonicalFilePath();
            entry.name = dir.relativeFilePath(entry.path);
            entry.name.chop(kind == Kind::Skill ? int(sizeof("/SKILL.md")) - 1 : 3);
            if (kind == Kind::Agent) {
                entry.agent = AgentFile::parse(header(entry.path));
                if (!entry.agent.name.isEmpty())
                    entry.name = entry.agent.name;
            }
            if (!entry.name.isEmpty() && isPlainName(entry.name))
                entries << entry;
        }
    }
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        if (a.agent.isChief() != b.agent.isChief())
            return a.agent.isChief();
        const int order = a.name.compare(b.name, Qt::CaseInsensitive);
        return order != 0 ? order < 0 : a.path < b.path;
    });
    return entries;
}

} // namespace

QString AgentCatalog::globalDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/opencode");
}

QString AgentCatalog::agentsDir(const QString &project, const QString &globalDir)
{
    return QDir(baseDir(project, globalDir)).filePath(AgentDirs.first());
}

QList<Entry> AgentCatalog::scan(const QString &project, const QString &globalDir)
{
    const QString base = baseDir(project, globalDir);
    QList<Entry> entries = readDirs(base, AgentDirs, Kind::Agent, project) + readDirs(base, CommandDirs, Kind::Command, project)
                           + readDirs(base, SkillDirs, Kind::Skill, project);
    QStringList settings;
    for (const QString &dir : project.isEmpty() ? QStringList{base} : QStringList{project, base}) {
        for (const char *name : {"opencode.json", "opencode.jsonc", "AGENTS.md"})
            settings << QDir(dir).filePath(QLatin1String(name));
    }
    for (const QString &path : std::as_const(settings)) {
        if (QFileInfo(path).isFile())
            entries << Entry{Kind::Setting, QFileInfo(path).fileName(), path, project, {}, QFileInfo(path).canonicalFilePath()};
    }
    return entries;
}

QStringList AgentCatalog::watchedDirs(const QString &project, const QString &globalDir)
{
    const QString base = baseDir(project, globalDir);
    // Parent de base : base peut naître plus tard.
    QStringList dirs = {QFileInfo(base).path(), base};
    for (const QString &name : AgentDirs + CommandDirs + SkillDirs) {
        const QString dir = QDir(base).filePath(name);
        dirs << dir;
        QDirIterator it(dir, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        for (int read = 0; it.hasNext() && read < 100; ++read)
            dirs << it.next();
    }
    dirs.removeIf([](const QString &dir) { return !QFileInfo(dir).isDir(); });
    return dirs;
}
