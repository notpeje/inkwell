#include "net/CurlCommand.h"

#include <QCoreApplication>
#include <QProcess>
#include <QRegularExpression>

namespace {

constexpr qsizetype MaxOutput = 32 * 1024 * 1024;   // liste d'un dossier démesuré
constexpr qsizetype MaxErrors = 64 * 1024;

QString &program()
{
    static QString name = QStringLiteral("curl");
    return name;
}

} // namespace

CurlCommand::CurlCommand(QObject *parent)
    : QObject(parent)
    , m_process(new QProcess(this))
{
    connect(m_process, &QProcess::readyReadStandardError, this, &CurlCommand::readProgress);
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] {
        m_output += m_process->readAllStandardOutput();
        if (m_output.size() > MaxOutput) {
            abort();
            Q_EMIT finished(-1, {}, tr("Réponse du serveur trop longue"));
        }
    });
    connect(m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        finish(status == QProcess::NormalExit ? code : -2);
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            Q_EMIT finished(-1, {}, tr("curl est introuvable : sudo apt install curl"));
    });
}

CurlCommand::~CurlCommand()
{
    abort();
}

void CurlCommand::setProgram(const QString &name)
{
    program() = name;
}

QByteArray CurlCommand::option(const char *name, const QString &value)
{
    QByteArray text = value.toUtf8();
    text.replace('\\', "\\\\").replace('"', "\\\"").replace('\n', "\\n").replace('\r', "\\r").replace('\t', "\\t");
    text.replace('\0', "");
    return QByteArray(name) + " = \"" + text + "\"\n";
}

QByteArray CurlCommand::flag(const char *name)
{
    return QByteArray(name) + '\n';
}

QString CurlCommand::describe(int code, const QString &detail)
{
    switch (code) {
    case -2:
        return tr("curl s'est arrêté brutalement");
    case 5:
    case 6:
        return tr("serveur introuvable (nom inconnu, ou pas de réseau)");
    case 7:
        return tr("connexion refusée : serveur éteint, ou mauvais port");
    case 9:
        return tr("accès refusé à ce dossier");
    case 23:
        return tr("écriture impossible sur ce disque");
    case 28:
        return tr("le serveur ne répond plus");
    case 35:
    case 64:
        return tr("connexion chiffrée impossible (%1)").arg(detail);
    case 60:
        return tr("identité du serveur non vérifiée");
    case 63:
        return tr("bien plus gros que la taille annoncée : relis le dossier, puis réessaie");
    case 67:
        return tr("identifiant ou mot de passe refusé");
    case 78:
        return tr("introuvable sur le serveur");
    default:
        return detail.isEmpty() ? tr("erreur %1 de curl").arg(code) : detail;
    }
}

bool CurlCommand::isRunning() const
{
    return m_process->state() != QProcess::NotRunning;
}

void CurlCommand::start(const QByteArray &config)
{
    if (isRunning())
        return;
    m_errors.clear();
    m_output.clear();
    m_percent = -1;
    // -q en premier : pas de ~/.curlrc.
    m_process->start(program(), {QStringLiteral("-q"), QStringLiteral("-K"), QStringLiteral("-")});
    // speed-* : abandon d'une connexion morte, sans limiter un long transfert.
    m_process->write("globoff\nshow-error\nprogress-bar\nconnect-timeout = 20\nspeed-limit = 1\nspeed-time = 60\n"
                     + config);
    m_process->closeWriteChannel();
}

void CurlCommand::abort()
{
    if (!isRunning())
        return;
    const QSignalBlocker blocker(m_process);
    m_process->kill();
    m_process->waitForFinished(2000);
}

void CurlCommand::readProgress()
{
    m_errors += m_process->readAllStandardError();
    static const QRegularExpression number(QStringLiteral("(\\d+)[.,]\\d%"));
    const QString tail = QString::fromUtf8(m_errors.last(qMin<qsizetype>(m_errors.size(), 400)));
    int percent = -1;
    for (auto it = number.globalMatch(tail); it.hasNext();)
        percent = it.next().captured(1).toInt();
    if (m_errors.size() > MaxErrors)
        m_errors = m_errors.last(MaxErrors / 2);
    if (percent >= 0 && percent != m_percent) {
        m_percent = percent;
        Q_EMIT progress(percent);
    }
}

void CurlCommand::finish(int code)
{
    m_errors += m_process->readAllStandardError();
    m_output += m_process->readAllStandardOutput();
    QString detail;
    if (code != 0) {
        static const QRegularExpression line(QStringLiteral("curl: \\(\\d+\\) ([^\\r\\n]*)"));
        detail = describe(code, line.match(QString::fromUtf8(m_errors)).captured(1));
    }
    const QByteArray output = std::exchange(m_output, {});
    m_errors.clear();
    Q_EMIT finished(code, output, detail);
}
