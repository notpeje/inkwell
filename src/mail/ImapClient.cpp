#include "mail/ImapClient.h"

#include <QHostAddress>
#include <QSslSocket>
#include <QTimer>

#include <algorithm>

namespace {

// Un serveur hostile peut envoyer sans fin ; de vrais échanges restent loin de ces bornes.
constexpr qsizetype MaxReceived = 256 * 1024 * 1024;   // par commande
constexpr qsizetype MaxFolders = 10000;
constexpr qsizetype MaxFolderName = 1000;
constexpr qint64 ReadBuffer = 4 * 1024 * 1024;

constexpr int Timeout = 45000;   // ms sans réponse pendant une commande

bool isThisMachine(const QString &host)
{
    return host == QLatin1String("localhost") || QHostAddress(host).isLoopback();
}

QString responseText(const QByteArray &response)
{
    // « A3 NO [CODE] texte » → texte
    QString text = QString::fromUtf8(response).trimmed().section(QLatin1Char(' '), 2);
    if (text.startsWith(QLatin1Char('[')))
        text = text.section(QLatin1Char(']'), 1).trimmed();
    return text.left(300);
}

} // namespace

ImapClient::ImapClient(QObject *parent)
    : QObject(parent)
    , m_socket(new QSslSocket(this))
    , m_timeout(new QTimer(this))
    , m_ssl(QSslConfiguration::defaultConfiguration())
{
    m_socket->setReadBufferSize(ReadBuffer);   // le reste attend sur le réseau, pas en mémoire
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(Timeout);
    connect(m_timeout, &QTimer::timeout, this, [this] { fail(tr("le serveur ne répond plus")); });
    connect(m_socket, &QSslSocket::readyRead, this, &ImapClient::onReadyRead);
    connect(m_socket, &QSslSocket::encrypted, this, [this] {
        // STARTTLS : tout reprend dans le canal chiffré.
        if (m_state == State::Login)
            login();
    });
    connect(m_socket, &QSslSocket::sslErrors, this, [this](const QList<QSslError> &errors) {
        if (!errors.isEmpty())
            fail(tr("certificat refusé : %1").arg(errors.first().errorString()));
    });
    connect(m_socket, &QAbstractSocket::errorOccurred, this, [this] {
        if (m_state != State::Closed)
            fail(m_socket->error() == QAbstractSocket::RemoteHostClosedError ? tr("connexion fermée par le serveur")
                                                                              : m_socket->errorString());
    });
}

ImapClient::~ImapClient()
{
    disconnect(m_socket, nullptr, this, nullptr);
}

void ImapClient::open(const MailSettings &settings)
{
    close();
    m_settings = settings;
    using Security = MailSettings::Security;
    if (settings.imapSecurity == Security::None && !isThisMachine(settings.imapHost)) {
        Q_EMIT failed(tr("connexion sans chiffrement refusée : imapSecurity doit valoir ssl ou starttls"));
        return;
    }
    m_state = State::Connecting;
    m_socket->setSslConfiguration(m_ssl);
    const auto port = static_cast<quint16>(settings.imapPort);
    if (settings.imapSecurity == Security::Ssl)
        m_socket->connectToHostEncrypted(settings.imapHost, port);
    else
        m_socket->connectToHost(settings.imapHost, port);
    m_state = State::Greeting;
    m_timeout->start();
    Q_EMIT stateChanged();
}

void ImapClient::close()
{
    if (m_state == State::Closed)
        return;
    m_state = State::Closed;
    m_timeout->stop();
    m_queue.clear();
    m_running = false;
    m_buffer.clear();
    m_needed = m_scanned = m_received = 0;
    m_summaryLimit = 0;
    m_capabilities.clear();
    m_folder.clear();
    m_socket->abort();
    Q_EMIT stateChanged();
}

void ImapClient::fail(const QString &error)
{
    if (m_state == State::Closed)
        return;
    close();
    Q_EMIT failed(error);
}

// --- Commandes ---------------------------------------------------------------------

void ImapClient::addString(QList<QByteArray> &pieces, const QByteArray &text)
{
    if (const QByteArray quoted = ImapParser::quoted(text); !quoted.isEmpty()) {
        pieces.last() += quoted;
        return;
    }
    pieces.last() += '{' + QByteArray::number(text.size()) + '}';
    pieces << text;
}

void ImapClient::run(const QByteArray &text, Handler done)
{
    run(QList<QByteArray>{text}, std::move(done));
}

void ImapClient::run(QList<QByteArray> pieces, Handler done)
{
    m_queue.enqueue({std::move(pieces), std::move(done)});
    if (!m_running)
        sendNext();
}

void ImapClient::runNext(const QByteArray &text, Handler done)
{
    // La tête de la file est la commande en cours, s'il y en a une.
    m_queue.insert(m_running ? 1 : 0, {QList<QByteArray>{text}, std::move(done)});
    if (!m_running)
        sendNext();
}

void ImapClient::sendNext()
{
    if (m_queue.isEmpty() || m_state == State::Closed)
        return;
    m_running = true;
    m_received = 0;
    m_piece = 0;
    m_queue.head().pieces.first().prepend('A' + QByteArray::number(++m_tag) + ' ');
    sendPiece();
    Q_EMIT stateChanged();
}

void ImapClient::sendPiece()
{
    m_socket->write(m_queue.head().pieces.at(m_piece++) + "\r\n");
    m_timeout->start();
}

void ImapClient::onReadyRead()
{
    m_buffer += m_socket->readAll();
    if (m_running || m_state == State::Greeting)
        m_timeout->start();   // un gros message arrive : tant que ça avance, on attend
    while (m_state != State::Closed && m_buffer.size() >= m_needed) {
        const qsizetype size = ImapParser::responseSize(m_buffer, &m_needed, &m_scanned);
        m_received += qMax<qsizetype>(size, 0);
        if (size < 0 || m_received > MaxReceived) {
            fail(tr("réponse démesurée du serveur"));
            return;
        }
        if (size == 0)
            return;
        m_needed = m_scanned = 0;
        const QByteArray response = m_buffer.first(size);
        m_buffer.remove(0, size);
        onResponse(response);
    }
}

void ImapClient::onResponse(const QByteArray &response)
{
    if (m_state == State::Greeting) {
        if (!response.startsWith("* OK") && !response.startsWith("* PREAUTH"))
            fail(responseText(response));
        else
            onGreeting();
        return;
    }
    if (response.startsWith('+')) {
        if (m_running && m_piece < m_queue.head().pieces.size())
            sendPiece();
        return;
    }
    if (response.startsWith("* ")) {
        onUntagged(ImapParser::parse(response.mid(2)));
        return;
    }
    if (!m_running || !response.startsWith(QByteArray('A' + QByteArray::number(m_tag) + ' ')))
        return;
    m_timeout->stop();
    m_running = false;
    const Command command = m_queue.dequeue();
    const bool ok = response.mid(response.indexOf(' ') + 1, 2).compare("OK", Qt::CaseInsensitive) == 0;
    command.done(ok, responseText(response));
    if (!m_running)
        sendNext();
    Q_EMIT stateChanged();
}

void ImapClient::onUntagged(const QList<ImapValue> &values)
{
    if (values.isEmpty())
        return;
    if (values.first().isAtom("CAPABILITY")) {
        m_capabilities.clear();
        for (const ImapValue &value : values)
            m_capabilities << value.text.toUpper();
    } else if (values.first().isAtom("LIST") && values.size() >= 4) {
        if (values.at(3).text.size() > MaxFolderName)
            return;
        if (m_folders.size() >= MaxFolders)
            fail(tr("réponse démesurée du serveur"));
        else
            m_folders << folderFrom(values);
    } else if (values.size() >= 2 && values.at(1).isAtom("EXISTS")) {
        m_exists = values.first().text.toInt();
    } else if (values.size() >= 3 && values.at(1).isAtom("FETCH")) {
        const ImapValue &data = values.at(2);
        if (const ImapValue body = data.after("BODY[]"); body.type == ImapValue::Type::String) {
            if (data.after("UID").text.toUInt() == m_bodyUid)
                m_body = body.text;
        } else {
            if (m_summaryLimit > 0 && m_summaries.size() >= m_summaryLimit)
                fail(tr("réponse démesurée du serveur"));
            else if (m_summaryLimit > 0)
                addSummary(data);
        }
    }
}

// --- Connexion ----------------------------------------------------------------------

void ImapClient::onGreeting()
{
    m_state = State::Login;
    if (m_settings.imapSecurity != MailSettings::Security::StartTls) {
        login();
        return;
    }
    run("STARTTLS", [this](bool ok, const QString &) {
        if (!ok) {
            fail(tr("le serveur refuse STARTTLS"));
            return;
        }
        // Rien de ce qui est arrivé en clair ne doit compter ensuite.
        m_buffer.clear();
        m_capabilities.clear();
        m_timeout->start();
        m_socket->startClientEncryption();
    });
}

void ImapClient::login()
{
    QList<QByteArray> pieces{"LOGIN "};
    addString(pieces, m_settings.login().toUtf8());
    pieces.last() += ' ';   // après un littéral, la suite de la commande y est collée
    addString(pieces, m_settings.password.toUtf8());
    run(pieces, [this](bool ok, const QString &text) {
        if (!ok) {
            fail(tr("identifiant ou mot de passe refusé (%1)").arg(text));
            return;
        }
        m_state = State::Ready;
        run("CAPABILITY", [](bool, const QString &) {});
        listFolders();
    });
}

void ImapClient::listFolders()
{
    m_folders.clear();
    run("LIST \"\" \"*\"", [this](bool ok, const QString &text) {
        if (!ok) {
            fail(text);
            return;
        }
        // Dossiers sans rôle annoncé : reconnus à leur nom habituel.
        const auto guess = [this](MailFolder::Role role, const QStringList &names) {
            if (std::any_of(m_folders.cbegin(), m_folders.cend(), [role](const MailFolder &f) { return f.role == role; }))
                return;
            for (MailFolder &folder : m_folders) {
                if (folder.role == MailFolder::Role::Other && names.contains(folder.name, Qt::CaseInsensitive)) {
                    folder.role = role;
                    return;
                }
            }
        };
        using Role = MailFolder::Role;
        guess(Role::Sent, {QStringLiteral("Sent"), QStringLiteral("Sent Items"), QStringLiteral("Sent Messages"),
                           QStringLiteral("Envoyés"), QStringLiteral("Éléments envoyés"), QStringLiteral("OUTBOX")});
        guess(Role::Trash, {QStringLiteral("Trash"), QStringLiteral("Corbeille"), QStringLiteral("Deleted Items"),
                            QStringLiteral("Deleted Messages"), QStringLiteral("Éléments supprimés")});
        guess(Role::Drafts, {QStringLiteral("Drafts"), QStringLiteral("Brouillons")});
        guess(Role::Junk, {QStringLiteral("Junk"), QStringLiteral("Spam"), QStringLiteral("Indésirables")});
        std::stable_sort(m_folders.begin(), m_folders.end(), [](const MailFolder &a, const MailFolder &b) {
            const auto rank = [](Role role) { return role == Role::Other ? 100 : static_cast<int>(role); };
            return rank(a.role) != rank(b.role) ? rank(a.role) < rank(b.role)
                                                : QString::localeAwareCompare(a.name, b.name) < 0;
        });
        Q_EMIT foldersListed(m_folders);
    });
}

MailFolder ImapClient::folderFrom(const QList<ImapValue> &values)
{
    // LIST (\HasNoChildren \Sent) "/" "Dossier/Sous-dossier"
    MailFolder folder;
    folder.path = values.at(3).text;
    folder.name = ImapParser::decodeFolder(folder.path);
    // Préfixe commun à tout le compte (« INBOX.Sent ») ou racine de Gmail : inutile à l'écran.
    const QString separator = QString::fromLatin1(values.at(2).text);
    for (const QString &prefix : {QStringLiteral("INBOX"), QStringLiteral("[Gmail]")}) {
        if (!separator.isEmpty() && folder.name.startsWith(prefix + separator) && folder.name.size() > prefix.size() + 1)
            folder.name.remove(0, prefix.size() + separator.size());
    }
    if (folder.path.compare("INBOX", Qt::CaseInsensitive) == 0) {
        folder.role = MailFolder::Role::Inbox;
        folder.name = tr("Boîte de réception");
    }
    for (const ImapValue &flag : values.at(1).items) {
        if (flag.isAtom("\\Noselect") || flag.isAtom("\\NonExistent"))
            folder.selectable = false;
        else if (flag.isAtom("\\Sent"))
            folder.role = MailFolder::Role::Sent;
        else if (flag.isAtom("\\Trash"))
            folder.role = MailFolder::Role::Trash;
        else if (flag.isAtom("\\Drafts"))
            folder.role = MailFolder::Role::Drafts;
        else if (flag.isAtom("\\Junk"))
            folder.role = MailFolder::Role::Junk;
    }
    return folder;
}

// --- Messages -----------------------------------------------------------------------

void ImapClient::list(const QByteArray &folder, int limit)
{
    if (!isReady())
        return;
    QList<QByteArray> pieces{"SELECT "};
    addString(pieces, folder);
    // La remise à zéro se fait au lancement de la commande : d'autres peuvent être en attente.
    run("NOOP", [this](bool, const QString &) { m_exists = 0; });
    run(pieces, [this, folder, limit](bool ok, const QString &text) {
        if (!ok) {
            Q_EMIT commandFailed(text);
            return;
        }
        m_folder = folder;
        fetchSummaries(folder, limit);
    });
}

void ImapClient::fetchSummaries(const QByteArray &folder, int limit)
{
    m_summaries.clear();
    const int total = m_exists;
    if (total == 0) {
        Q_EMIT messagesListed(folder, {}, 0);
        return;
    }
    // Le double : un serveur peut annoncer deux fois un message.
    m_summaryLimit = 2 * static_cast<qsizetype>(qMin(limit, total)) + 100;
    const QByteArray range = QByteArray::number(qMax(1, total - limit + 1)) + ':' + QByteArray::number(total);
    runNext("FETCH " + range + " (UID FLAGS INTERNALDATE RFC822.SIZE BODY.PEEK[HEADER.FIELDS (FROM TO SUBJECT DATE)])",
        [this, folder, total](bool ok, const QString &text) {
            m_summaryLimit = 0;
            if (!ok) {
                Q_EMIT commandFailed(text);
                return;
            }
            std::stable_sort(m_summaries.begin(), m_summaries.end(),
                             [](const MailSummary &a, const MailSummary &b) { return a.uid > b.uid; });
            Q_EMIT messagesListed(folder, m_summaries, total);
        });
}

void ImapClient::addSummary(const ImapValue &data)
{
    MailSummary summary;
    summary.uid = data.after("UID").text.toUInt();
    summary.size = data.after("RFC822.SIZE").text.toLongLong();
    QByteArray headers;
    for (qsizetype i = 0; i + 1 < data.items.size(); i += 2) {
        if (data.items.at(i).text.startsWith("BODY[HEADER"))
            headers = data.items.at(i + 1).text;
    }
    // Simple changement de drapeau annoncé par le serveur : pas un message de la liste.
    if (summary.uid == 0 || headers.isEmpty())
        return;
    for (const ImapValue &flag : data.after("FLAGS").items) {
        if (flag.isAtom("\\Deleted"))
            return;
        summary.seen = summary.seen || flag.isAtom("\\Seen");
        summary.answered = summary.answered || flag.isAtom("\\Answered");
    }
    const auto first = [&headers](const char *name) {
        return MailAddress::parseList(MimeMessage::header(headers, name)).value(0);
    };
    summary.from = first("From");
    summary.to = first("To");
    summary.subject = MimeMessage::decodeSubject(headers);
    summary.date = MimeMessage::parseDate(MimeMessage::header(headers, "Date"));
    if (!summary.date.isValid()) {   // « 17-Jul-1996 02:44:25 -0700 »
        QString received = QString::fromLatin1(data.after("INTERNALDATE").text).trimmed();
        if (received.size() > 11)
            received.replace(received.indexOf(QLatin1Char('-')), 1, QLatin1Char(' '))
                .replace(received.indexOf(QLatin1Char('-')), 1, QLatin1Char(' '));
        summary.date = QDateTime::fromString(received, Qt::RFC2822Date);
    }
    m_summaries << summary;
}

void ImapClient::fetch(quint32 uid)
{
    if (!isReady())
        return;
    m_bodyUid = uid;
    run("UID FETCH " + QByteArray::number(uid) + " (UID BODY.PEEK[])", [this, uid](bool ok, const QString &text) {
        const QByteArray body = std::exchange(m_body, {});
        if (uid != m_bodyUid)
            return;   // un autre message a été choisi entre-temps
        if (!ok || body.isEmpty())
            Q_EMIT commandFailed(ok ? tr("message introuvable, relis le dossier") : text);
        else
            Q_EMIT messageFetched(uid, body);
    });
}

void ImapClient::markSeen(quint32 uid, bool seen)
{
    if (!isReady())
        return;
    run("UID STORE " + QByteArray::number(uid) + (seen ? " +" : " -") + "FLAGS.SILENT (\\Seen)",
        [this](bool ok, const QString &text) {
            if (!ok)
                Q_EMIT commandFailed(text);
        });
}

void ImapClient::markAnswered(quint32 uid)
{
    if (isReady())
        run("UID STORE " + QByteArray::number(uid) + " +FLAGS.SILENT (\\Answered)", [](bool, const QString &) {});
}

void ImapClient::move(quint32 uid, const QByteArray &folder)
{
    if (!isReady())
        return;
    const QByteArray id = QByteArray::number(uid);
    const bool atomic = m_capabilities.contains("MOVE");
    QList<QByteArray> pieces{(atomic ? "UID MOVE " : "UID COPY ") + id + ' '};
    addString(pieces, folder);
    run(pieces, [this, uid, id, atomic](bool ok, const QString &text) {
        if (!ok) {
            Q_EMIT commandFailed(text);
            return;
        }
        if (atomic) {
            Q_EMIT removed(uid);
            return;
        }
        // Copie faite : l'original est marqué. Sans UIDPLUS, il n'est pas purgé : EXPUNGE seul
        // emporterait aussi des messages marqués par un autre logiciel.
        runNext("UID STORE " + id + " +FLAGS.SILENT (\\Deleted)", [this, uid, id](bool stored, const QString &error) {
            if (!stored) {
                Q_EMIT commandFailed(error);
                return;
            }
            if (m_capabilities.contains("UIDPLUS"))
                runNext("UID EXPUNGE " + id, [](bool, const QString &) {});
            Q_EMIT removed(uid);
        });
    });
}

void ImapClient::append(const QByteArray &folder, const QByteArray &message)
{
    if (!isReady())
        return;
    QList<QByteArray> pieces{"APPEND "};
    const QByteArray name = ImapParser::quoted(folder);
    if (name.isEmpty())
        return;   // un nom de dossier IMAP est toujours en ASCII
    pieces.last() += name + " (\\Seen) {" + QByteArray::number(message.size()) + '}';
    pieces << message;
    run(pieces, [this](bool ok, const QString &text) {
        if (!ok)
            Q_EMIT commandFailed(tr("copie dans les messages envoyés refusée : %1").arg(text));
    });
}
