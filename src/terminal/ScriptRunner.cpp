#include "terminal/ScriptRunner.h"

#include "terminal/TerminalPanel.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

namespace {

QString baseName(const QString &program)
{
    return program.mid(program.lastIndexOf(QLatin1Char('/')) + 1);
}

// Interpréteur de la ligne #! et ses options ; vide : pas de ligne #!, ou programme d'un
// autre langage.
QStringList shebang(const QString &language, const QString &firstLine)
{
    if (!firstLine.startsWith(QLatin1String("#!")))
        return {};
    static const QRegularExpression spaces(QStringLiteral("[ \\t]+"));
    QStringList words = firstLine.mid(2).trimmed().split(spaces, Qt::SkipEmptyParts);
    if (!words.isEmpty() && baseName(words.constFirst()) == QLatin1String("env")) {
        // « env -S VAR=1 python3 -u » : options et variables d'env passées.
        words.removeFirst();
        while (!words.isEmpty()
               && (words.constFirst().startsWith(QLatin1Char('-')) || words.constFirst().contains(QLatin1Char('='))))
            words.removeFirst();
    }
    if (words.isEmpty())
        return {};
    static const QRegularExpression shells(QStringLiteral("^(sh|bash|dash|ksh|zsh)$"));
    static const QRegularExpression pythons(QStringLiteral("^python(3(\\.[0-9]+)?)?$"));
    const QRegularExpression &known = language == QLatin1String("python") ? pythons : shells;
    return known.match(baseName(words.constFirst())).hasMatch() ? words : QStringList();
}

QString defaultProgram(const QString &language, const QString &path)
{
    if (language == QLatin1String("python"))
        return QStringLiteral("python3");
    const QString suffix = QFileInfo(path).suffix();
    return suffix == QLatin1String("zsh") || suffix == QLatin1String("ksh") ? suffix : QStringLiteral("bash");
}

// Python de l'environnement virtuel du script, sinon du projet ; vide : aucun.
QString virtualEnvPython(const QString &scriptDir, const QString &projectDir)
{
    for (const QString &dir : {scriptDir, projectDir}) {
        if (dir.isEmpty())
            continue;
        for (const QLatin1String name : {QLatin1String(".venv"), QLatin1String("venv")}) {
            const QFileInfo python(dir + QLatin1Char('/') + name + QLatin1String("/bin/python"));
            if (python.isFile() && python.isExecutable())
                return python.absoluteFilePath();
        }
    }
    return {};
}

// Apostrophes seulement si le mot en a besoin : la commande se lit dans le terminal.
QString word(const QString &text)
{
    static const QRegularExpression plain(QStringLiteral("^[A-Za-z0-9_./+-]+$"));
    return plain.match(text).hasMatch() ? text : TerminalPanel::shellQuote(text);
}

} // namespace

bool ScriptRunner::supports(const QString &language)
{
    return language == QLatin1String("python") || language == QLatin1String("bash");
}

std::optional<QString> ScriptRunner::command(const QString &language, const QString &path,
                                             const QString &firstLine, const QString &projectDir)
{
    if (!supports(language) || path.isEmpty())
        return std::nullopt;
    const QFileInfo script(path);
    const QString dir = script.absolutePath();

    QStringList interpreter = shebang(language, firstLine);
    if (interpreter.isEmpty())
        interpreter << defaultProgram(language, path);
    const QString name = baseName(interpreter.constFirst());
    if (name == QLatin1String("python") || name == QLatin1String("python3")) {
        if (const QString python = virtualEnvPython(dir, projectDir); !python.isEmpty())
            interpreter.first() = python;
    }
    // env prendrait « /a=b/python » pour une variable : chemin relatif au dossier du script.
    if (interpreter.constFirst().contains(QLatin1Char('=')))
        interpreter.first() = QDir(dir).relativeFilePath(interpreter.constFirst());

    QStringList words = {QStringLiteral("env"), QStringLiteral("-C"), TerminalPanel::shellQuote(dir)};
    for (const QString &part : std::as_const(interpreter))
        words << word(part);
    // Nom seul, on est dans son dossier ; « ./ » devant un nom qui passerait pour une option.
    const QString file = script.fileName();
    words << word(file.startsWith(QLatin1Char('-')) ? QStringLiteral("./") + file : file);
    const QString command = words.join(QLatin1Char(' '));
    if (!TerminalPanel::isSafeToType(command))
        return std::nullopt;
    return command;
}
