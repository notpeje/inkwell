#include "notebook/Keyring.h"

#include <QDir>
#include <QProcess>
#include <QStandardPaths>

namespace {

constexpr int Timeout = 60000;   // ms : le trousseau peut demander son propre mot de passe

bool run(const QStringList &arguments, const QByteArray &input, QByteArray *output)
{
    const QString tool = QStandardPaths::findExecutable(QStringLiteral("secret-tool"));
    if (tool.isEmpty())
        return false;
    QProcess process;
    process.setWorkingDirectory(QDir::rootPath());
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start(tool, arguments);
    if (!process.waitForStarted())
        return false;
    process.write(input);
    process.closeWriteChannel();
    if (!process.waitForFinished(Timeout)) {
        process.kill();
        process.waitForFinished();
        return false;
    }
    if (output)
        *output = process.readAllStandardOutput();
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

QStringList attributes(const QString &id)
{
    return {QStringLiteral("application"), QStringLiteral("inkwell"), QStringLiteral("coffre"), id};
}

} // namespace

bool Keyring::isAvailable()
{
    return !QStandardPaths::findExecutable(QStringLiteral("secret-tool")).isEmpty();
}

QString Keyring::load(const QString &id)
{
    QByteArray output;
    if (!run(QStringList{QStringLiteral("lookup")} + attributes(id), {}, &output))
        return {};
    QString password = QString::fromUtf8(output);
    if (password.endsWith(QLatin1Char('\n')))
        password.chop(1);
    return password;
}

bool Keyring::store(const QString &id, const QString &password)
{
    return run(QStringList{QStringLiteral("store"), QStringLiteral("--label=Cahier Inkwell")} + attributes(id),
               password.toUtf8(), nullptr);
}

void Keyring::clear(const QString &id)
{
    run(QStringList{QStringLiteral("clear")} + attributes(id), {}, nullptr);
}
