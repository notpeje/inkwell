#include "git/GitCommand.h"

#include "git/GitRepository.h"
#include "git/GitSafety.h"

#include <QProcess>

#include <utility>

GitCommand::GitCommand(QObject *parent)
    : QObject(parent)
{
}

GitCommand::~GitCommand()
{
    // Processus encore en vie (en cours, ou abandonné pas encore mort) : tués et attendus
    // ici, sans signal vers cet objet (un QProcess détruit en marche avertit).
    for (QProcess *process : findChildren<QProcess *>(Qt::FindDirectChildrenOnly)) {
        process->disconnect(this);
        if (process->state() != QProcess::NotRunning) {
            process->kill();
            process->waitForFinished(1000);
        }
    }
}

void GitCommand::start(const QString &dir, const QStringList &args, qsizetype maxOutput)
{
    stop();
    m_dir = dir;
    m_args = args;
    m_maxOutput = maxOutput;
    m_output.clear();
    const QString program = GitRepository::gitProgram();
    if (program.isEmpty() || dir.isEmpty()) {
        Q_EMIT finished(Result{});   // jamais dans le dossier courant par défaut
        return;
    }
    QProcess *config = spawn(&GitCommand::onConfigEnd);
    config->setWorkingDirectory(dir);
    config->start(program, GitSafety::configArguments());
}

void GitCommand::stop()
{
    if (!m_process)
        return;
    discard(std::exchange(m_process, nullptr));
    m_output.clear();
}

void GitCommand::discard(QProcess *process)
{
    process->disconnect(this);
    if (process->state() == QProcess::NotRunning) {
        process->deleteLater();   // pas pendant son propre signal
        return;
    }
    // Détruit une fois mort : un QProcess détruit en marche bloque et avertit.
    connect(process, &QProcess::finished, process, &QObject::deleteLater);
    process->kill();
}

QProcess *GitCommand::spawn(void (GitCommand::*onEnd)(QProcess *))
{
    auto *process = new QProcess(this);
    m_process = process;
    // Les deux signaux peuvent suivre un échec : seul le premier compte.
    auto end = [this, process, onEnd] {
        if (m_process == process)
            (this->*onEnd)(process);
    };
    connect(process, &QProcess::finished, this, end);
    connect(process, &QProcess::errorOccurred, this, [end](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            end();
    });
    return process;
}

void GitCommand::onConfigEnd(QProcess *config)
{
    // Sortie 1 : aucun filtre. Sans la liste complète, la commande n'est pas lancée.
    Result refused;
    refused.started = config->error() != QProcess::FailedToStart;
    refused.exited = refused.started && config->exitStatus() == QProcess::NormalExit;
    if (!refused.exited || config->exitCode() > 1) {
        refused.errors = config->readAllStandardError();
        finish(std::move(refused));
        return;
    }
    const auto settings = GitSafety::filterSettings(config->readAllStandardOutput());
    if (!settings) {
        refused.errors = tr("Dépôt refusé : sa configuration contient un filtre au nom illisible").toUtf8();
        finish(std::move(refused));
        return;
    }
    m_process = nullptr;
    discard(config);
    startGit(*settings);
}

void GitCommand::startGit(const QList<Setting> &settings)
{
    QProcess *process = spawn(&GitCommand::onGitEnd);
    if (m_maxOutput > 0)
        connect(process, &QProcess::readyReadStandardOutput, this, &GitCommand::onReadyRead);
    process->setWorkingDirectory(m_dir);
    process->setProcessEnvironment(GitSafety::environment(QProcessEnvironment::systemEnvironment(), settings));
    process->start(GitRepository::gitProgram(), GitSafety::baseOptions() + m_args);
}

void GitCommand::onReadyRead()
{
    if (!m_process)
        return;
    m_output += m_process->readAllStandardOutput();
    if (!clip(m_output))
        return;
    // Trop long : la suite n'est pas lue.
    Result result;
    result.started = result.exited = true;
    result.exitCode = 0;
    result.output = std::exchange(m_output, {});
    result.truncated = true;
    finish(std::move(result));
}

bool GitCommand::clip(QByteArray &output) const
{
    if (m_maxOutput <= 0 || output.size() <= m_maxOutput)
        return false;
    output.truncate(m_maxOutput);
    output.truncate(output.lastIndexOf('\n') + 1);   // dernière ligne entière
    return true;
}

void GitCommand::onGitEnd(QProcess *process)
{
    Result result;
    result.started = process->error() != QProcess::FailedToStart;
    result.exited = result.started && process->exitStatus() == QProcess::NormalExit;
    result.exitCode = result.exited ? process->exitCode() : -1;
    result.output = std::exchange(m_output, {}) + process->readAllStandardOutput();
    result.truncated = clip(result.output);
    result.errors = process->readAllStandardError();
    finish(std::move(result));
}

void GitCommand::finish(Result result)
{
    discard(std::exchange(m_process, nullptr));   // arrêté s'il tourne encore (sortie coupée)
    Q_EMIT finished(result);
}
