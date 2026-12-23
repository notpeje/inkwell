#include "mail/MailSender.h"

#include "transfer/CurlCommand.h"

#include <QHostAddress>
#include <QTemporaryFile>

MailSender::MailSender(QObject *parent)
    : QObject(parent)
    , m_curl(new CurlCommand(this))
{
    connect(m_curl, &CurlCommand::finished, this, [this](int code, const QByteArray &, const QString &error) {
        m_file.reset();
        if (code == 0)
            Q_EMIT sent();
        else
            Q_EMIT failed(error);
    });
}

MailSender::~MailSender() = default;

bool MailSender::isSending() const
{
    return m_curl->isRunning();
}

QByteArray MailSender::curlConfig(const MailSettings &settings, const QStringList &recipients, const QString &file)
{
    using Security = MailSettings::Security;
    const QString scheme = settings.smtpSecurity == Security::Ssl ? QStringLiteral("smtps") : QStringLiteral("smtp");
    QByteArray config = CurlCommand::option("proto", QStringLiteral("=smtp,smtps"));
    config += CurlCommand::option("url", QStringLiteral("%1://%2:%3").arg(scheme, settings.smtpHost).arg(settings.smtpPort));
    if (settings.smtpSecurity == Security::StartTls)
        config += CurlCommand::flag("ssl-reqd");   // jamais de repli en clair
    if (!settings.password.isEmpty())
        config += CurlCommand::option("user", settings.login() + QLatin1Char(':') + settings.password);
    config += CurlCommand::option("mail-from", settings.address);
    for (const QString &recipient : recipients)
        config += CurlCommand::option("mail-rcpt", recipient);
    return config + CurlCommand::option("upload-file", file);
}

void MailSender::send(const MailSettings &settings, const QStringList &recipients, const QByteArray &message)
{
    if (isSending())
        return;
    const bool local = settings.smtpHost == QLatin1String("localhost") || QHostAddress(settings.smtpHost).isLoopback();
    if (settings.smtpSecurity == MailSettings::Security::None && !local) {
        Q_EMIT failed(tr("envoi sans chiffrement refusé : smtpSecurity doit valoir ssl ou starttls"));
        return;
    }
    m_file = std::make_unique<QTemporaryFile>();   // droits 600
    if (!m_file->open() || m_file->write(message) != message.size() || !m_file->flush()) {
        m_file.reset();
        Q_EMIT failed(tr("fichier temporaire impossible à écrire"));
        return;
    }
    m_curl->start(curlConfig(settings, recipients, m_file->fileName()));
}
