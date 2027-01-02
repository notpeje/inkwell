#include "lint/LintTool.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

namespace {

// Position d'un linter (depuis 1) → depuis 0.
int zeroBased(const QJsonValue &value)
{
    return std::max(0, value.toInt(1) - 1);
}

LintProblem::Severity ruffSeverity(const QString &code)
{
    // Ce qui échouera à l'exécution : syntaxe, nom inconnu, « return » hors d'une fonction…
    static const QRegularExpression fatal(QStringLiteral("^(invalid-syntax|E9\\d*|F82\\d|F7\\d\\d)$"));
    return code.isEmpty() || fatal.match(code).hasMatch() ? LintProblem::Severity::Error
                                                          : LintProblem::Severity::Warning;
}

LintProblem::Severity shellSeverity(const QString &level)
{
    if (level == QLatin1String("error"))
        return LintProblem::Severity::Error;
    return level == QLatin1String("warning") ? LintProblem::Severity::Warning : LintProblem::Severity::Info;
}

} // namespace

std::optional<LintTool::Id> LintTool::forText(const QString &language, const QString &path, const QString &firstLine)
{
    if (language == QLatin1String("python"))
        return Id::Ruff;
    if (language != QLatin1String("bash"))
        return std::nullopt;
    const bool shebang = firstLine.startsWith(QLatin1String("#!"));
    if (shebang ? firstLine.contains(QLatin1String("zsh"))
                : path.endsWith(QLatin1String(".zsh"), Qt::CaseInsensitive)
                      || path.endsWith(QLatin1String(".zshrc"), Qt::CaseInsensitive))
        return std::nullopt;
    return Id::ShellCheck;
}

QString LintTool::program(Id id)
{
    return id == Id::Ruff ? QStringLiteral("ruff") : QStringLiteral("shellcheck");
}

QString LintTool::executable(Id id)
{
    const QString found = QStandardPaths::findExecutable(program(id));
    // ~/.local/bin (uv, pipx) manque au PATH tant que la session n'a pas été rouverte.
    return found.isEmpty() ? QStandardPaths::findExecutable(program(id), {QDir::homePath() + QStringLiteral("/.local/bin")})
                           : found;
}

QStringList LintTool::arguments(Id id, const QString &path, const QString &firstLine)
{
    if (id == Id::Ruff) {
        QStringList args = {QStringLiteral("check"), QStringLiteral("--output-format=json"),
                            QStringLiteral("--no-cache"), QStringLiteral("--no-fix")};
        if (!path.isEmpty())
            args << QStringLiteral("--stdin-filename=") + path;
        return args << QStringLiteral("-");
    }
    QStringList args = {QStringLiteral("--norc"), QStringLiteral("--format=json1")};
    // Sans ligne #!, shellcheck demande lequel.
    if (!firstLine.startsWith(QLatin1String("#!")))
        args << (path.endsWith(QLatin1String(".ksh"), Qt::CaseInsensitive) ? QStringLiteral("--shell=ksh") : QStringLiteral("--shell=bash"));
    return args << QStringLiteral("-");
}

std::optional<QList<LintProblem>> LintTool::parse(Id id, const QByteArray &output)
{
    const QJsonDocument doc = QJsonDocument::fromJson(output);
    const QJsonValue list = id == Id::Ruff ? (doc.isArray() ? QJsonValue(doc.array()) : QJsonValue())
                                           : doc.object().value(QLatin1String("comments"));
    if (!list.isArray())
        return std::nullopt;
    QList<LintProblem> problems;
    for (const QJsonValue &value : list.toArray()) {
        const QJsonObject o = value.toObject();
        LintProblem p;
        p.message = o.value(QLatin1String("message")).toString();
        if (id == Id::Ruff) {
            const QJsonObject from = o.value(QLatin1String("location")).toObject();
            const QJsonObject to = o.value(QLatin1String("end_location")).toObject();
            p.line = zeroBased(from.value(QLatin1String("row")));
            p.column = zeroBased(from.value(QLatin1String("column")));
            p.endLine = zeroBased(to.value(QLatin1String("row")));
            p.endColumn = zeroBased(to.value(QLatin1String("column")));
            p.code = o.value(QLatin1String("code")).toString();
            p.severity = ruffSeverity(p.code);
        } else {
            p.line = zeroBased(o.value(QLatin1String("line")));
            p.column = zeroBased(o.value(QLatin1String("column")));
            p.endLine = zeroBased(o.value(QLatin1String("endLine")));
            p.endColumn = zeroBased(o.value(QLatin1String("endColumn")));
            p.code = QStringLiteral("SC%1").arg(o.value(QLatin1String("code")).toInt());
            p.severity = shellSeverity(o.value(QLatin1String("level")).toString());
        }
        problems << p;
    }
    std::stable_sort(problems.begin(), problems.end(), [](const LintProblem &a, const LintProblem &b) {
        return std::pair(a.line, a.column) < std::pair(b.line, b.column);
    });
    return problems;
}
