#include "transfer/RemoteSite.h"

#include "net/CurlCommand.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>

namespace {

QString expand(const QString &path)
{
    return path.startsWith(QLatin1String("~/")) ? QDir::homePath() + path.mid(1) : path;
}

} // namespace

RemoteSite::RemoteSite(const ServerSettings &settings)
    : m_settings(settings)
{
}

QString RemoteSite::problem() const
{
    // Le nom entre dans une URL : rien qui puisse en changer le sens.
    for (const QChar c : m_settings.host) {
        if (!c.isLetterOrNumber() && !QStringLiteral(".-:[]_").contains(c))
            return QObject::tr("nom de serveur invalide : %1").arg(m_settings.host);
    }
    if (isSftp()) {
        if (!m_settings.keyFile.isEmpty() && !QFileInfo::exists(expand(m_settings.keyFile)))
            return QObject::tr("clé SSH introuvable : %1").arg(m_settings.keyFile);
        // Sans ce fichier, un vieux curl accepterait n'importe quel serveur.
        if (!QFileInfo::exists(QDir::homePath() + QStringLiteral("/.ssh/known_hosts")))
            return QObject::tr("serveur encore inconnu. Tape une fois dans un terminal : %1").arg(sshCommand());
    }
    return {};
}

QString RemoteSite::sshCommand() const
{
    QString command = QStringLiteral("ssh ");
    if (m_settings.port > 0)
        command += QStringLiteral("-p %1 ").arg(m_settings.port);
    return command + (m_settings.user.isEmpty() ? QString() : m_settings.user + QLatin1Char('@')) + m_settings.host;
}

QString RemoteSite::keyFile() const
{
    if (!m_settings.keyFile.isEmpty())
        return expand(m_settings.keyFile);
    if (!m_settings.password.isEmpty())
        return {};
    // curl n'essaie de lui-même que id_rsa et id_dsa.
    for (const char *name : {"id_ed25519", "id_ecdsa", "id_rsa"}) {
        const QString path = QDir::homePath() + QStringLiteral("/.ssh/") + QLatin1String(name);
        if (QFileInfo::exists(path))
            return path;
    }
    return {};
}

QByteArray RemoteSite::connection() const
{
    using Protocol = ServerSettings::Protocol;
    const QString key = isSftp() ? keyFile() : QString();
    QString user = m_settings.user;
    if (user.isEmpty())
        user = isSftp() ? qEnvironmentVariable("USER") : QStringLiteral("anonymous");
    QByteArray config = CurlCommand::option("user", user + QLatin1Char(':') + (key.isEmpty() ? m_settings.password : QString()));
    if (!key.isEmpty()) {
        config += CurlCommand::option("key", key);
        if (!m_settings.password.isEmpty())
            config += CurlCommand::option("pass", m_settings.password);
    }
    if (isSftp()) {
        config += CurlCommand::option("proto", QStringLiteral("=sftp"));
    } else {
        config += CurlCommand::option("proto", QStringLiteral("=ftp,ftps"));
        config += CurlCommand::option("ftp-method", QStringLiteral("singlecwd"));
        if (m_settings.protocol == Protocol::Ftps)
            config += CurlCommand::flag("ssl-reqd");   // jamais de repli en clair
    }
    return config;
}

QString RemoteSite::url(const QString &path, bool isFolder) const
{
    using Protocol = ServerSettings::Protocol;
    // Port 990 : FTPS « implicite », chiffré dès la connexion.
    const bool implicit = m_settings.protocol == Protocol::Ftps && m_settings.port == 990;
    QString result = (isSftp() ? QStringLiteral("sftp://") : implicit ? QStringLiteral("ftps://") : QStringLiteral("ftp://"))
                     + m_settings.host;
    if (m_settings.port > 0)
        result += QStringLiteral(":%1").arg(m_settings.port);
    result += QLatin1Char('/');
    if (!isSftp())
        result += QStringLiteral("%2F");   // chemin absolu, et non depuis l'accueil
    QStringList parts;
    for (const QString &part : path.split(QLatin1Char('/'), Qt::SkipEmptyParts))
        parts << QString::fromLatin1(QUrl::toPercentEncoding(part));
    result += parts.join(QLatin1Char('/'));
    return isFolder && !parts.isEmpty() ? result + QLatin1Char('/') : result;
}

QByteArray RemoteSite::home() const
{
    return connection() + CurlCommand::flag("head") + CurlCommand::option("output", QStringLiteral("/dev/null"))
           + CurlCommand::option("write-out", QStringLiteral("%{ftp_entry_path}"))
           + CurlCommand::option("url", url(QStringLiteral("/"), true));
}

QByteArray RemoteSite::list(const QString &dir) const
{
    return connection() + CurlCommand::option("url", url(dir, true));
}

QByteArray RemoteSite::download(const QString &remote, const QString &local, qint64 size) const
{
    // Arrêt si le serveur envoie bien plus que ce qu'il annonçait : il remplirait le disque. Marge pour
    // un fichier qui grossit (journal).
    constexpr qint64 Margin = 64 * 1000 * 1000;
    const qint64 announced = qMin(size, qint64(1) << 60);
    const QByteArray limit = size == UnknownSize
        ? QByteArray()
        : CurlCommand::option("max-filesize", QString::number(announced + qMax(announced, Margin)));
    return connection() + limit
           + CurlCommand::option("output", local) + CurlCommand::option("url", url(remote, false));
}

QByteArray RemoteSite::upload(const QString &local, const QString &remote) const
{
    return connection() + CurlCommand::flag("ftp-create-dirs") + CurlCommand::option("upload-file", local)
           + CurlCommand::option("url", url(remote, false));
}

QString RemoteSite::quoted(const QString &path)
{
    QString text = path;
    text.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('"'), QLatin1String("\\\""));
    return QLatin1Char('"') + text + QLatin1Char('"');
}

QByteArray RemoteSite::quote(const QStringList &commands) const
{
    QByteArray config = connection() + CurlCommand::flag("head")
                        + CurlCommand::option("output", QStringLiteral("/dev/null"));
    for (const QString &command : commands)
        config += CurlCommand::option("quote", command);
    return config + CurlCommand::option("url", url(QStringLiteral("/"), true));
}

QByteArray RemoteSite::rename(const QString &from, const QString &to) const
{
    if (isSftp())
        return quote({QStringLiteral("rename ") + quoted(from) + QLatin1Char(' ') + quoted(to)});
    return quote({QStringLiteral("RNFR ") + from, QStringLiteral("RNTO ") + to});
}

QByteArray RemoteSite::remove(const QString &path, bool isFolder) const
{
    if (isSftp())
        return quote({(isFolder ? QStringLiteral("rmdir ") : QStringLiteral("rm ")) + quoted(path)});
    return quote({(isFolder ? QStringLiteral("RMD ") : QStringLiteral("DELE ")) + path});
}

QByteArray RemoteSite::makeFolder(const QString &path) const
{
    if (isSftp())
        return quote({QStringLiteral("mkdir ") + quoted(path)});
    return quote({QStringLiteral("MKD ") + path});
}
