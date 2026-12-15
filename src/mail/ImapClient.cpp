#include "mail/ImapClient.h"

#include "mail/ImapParser.h"
#include "mail/MimeMessage.h"

#include <QHostAddress>
#include <QSslSocket>
#include <QTimer>

#include <algorithm>

ImapClient::ImapClient(QObject *parent)
    : QObject(parent)
    , m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, [this] {
        fail(tr("pas de réponse de %1 après %2 s").arg(m_settings.host).arg(m_timeoutMs / 1000));
    });
}

ImapClient::~ImapClient()
{
    if (m_socket)
        m_socket->disconnect(this);   // plus de signal pendant la destruction
}

bool ImapClient::isLocalHost(const QString &host)
{
    return host.compare(QLatin1String("localhost"), Qt::CaseInsensitive) == 0 || QHostAddress(host).isLoopback();
}

void ImapClient::open(const MailSettings &settings)
{
    close();
    m_settings = settings;
    m_folder.clear();
    if (!settings.isConfigured()) {
        fail(tr("non configurés : section « mail » de config.json (host, user, password)"));
        return;
    }
    if (settings.security != QLatin1String("tls") && !isLocalHost(settings.host)) {
        fail(tr("connexion sans chiffrement refusée vers %1 (mail.security)").arg(settings.host));
        return;
    }
    m_queue = {Command{Kind::List}};
    connectToServer();
}

void ImapClient::close()
{
    m_queue.clear();
    if (!m_socket)
        return;
    QSslSocket *socket = m_socket;
    const bool polite = m_state == State::Ready;
    dropSocket();
    if (!polite)
        return;
    // Au revoir envoyé en arrière-plan ; dropSocket a prévu la destruction du socket.
    socket->write("z LOGOUT\r\n");
    socket->disconnectFromHost();
}

void ImapClient::dropSocket()
{
    m_timer->stop();
    m_state = State::Closed;
    m_buffer.clear();
    m_continuation.clear();
    m_examined.clear();
    m_body.clear();
    if (QSslSocket *socket = std::exchange(m_socket, nullptr)) {
        socket->disconnect(this);
        QTimer::singleShot(1000, socket, &QObject::deleteLater);   // ferme s'il est encore ouvert
    }
    updateLink();   // en dernier : le signal peut relancer une connexion
}

void ImapClient::setState(State state)
{
    m_state = state;
    updateLink();
}

void ImapClient::updateLink()
{
    Link link = Link::Connected;
    if (m_state == State::Closed)
        link = Link::Closed;
    else if (m_state == State::Connecting || m_state == State::Greeting
             || (m_state == State::Running && m_current.kind == Kind::Login))
        link = Link::Connecting;
    if (link == m_link)
        return;
    m_link = link;
    Q_EMIT linkChanged(link);
}

void ImapClient::connectToServer()
{
    setState(State::Connecting);
    m_socket = new QSslSocket(this);
    connect(m_socket, &QSslSocket::readyRead, this, &ImapClient::onReadyRead);
    connect(m_socket, &QSslSocket::errorOccurred, this, &ImapClient::onSocketError);
    m_timer->start(m_timeoutMs);
    const auto port = static_cast<quint16>(m_settings.port);
    if (m_settings.security == QLatin1String("tls")) {
        // Certificat refusé : sslErrors jamais ignoré, la connexion échoue d'elle-même.
        connect(m_socket, &QSslSocket::encrypted, this, &ImapClient::onConnected);
        m_socket->connectToHostEncrypted(m_settings.host, port);
    } else {
        connect(m_socket, &QSslSocket::connected, this, &ImapClient::onConnected);
        m_socket->connectToHost(m_settings.host, port);
    }
}

void ImapClient::onConnected()
{
    setState(State::Greeting);
}

void ImapClient::onSocketError()
{
    // Fermé par le serveur alors que rien n'est en cours (inactivité) : pas une erreur, la
    // prochaine demande se reconnecte.
    if (m_state == State::Ready) {
        dropSocket();
        return;
    }
    fail(m_socket->error() == QAbstractSocket::RemoteHostClosedError
             ? tr("connexion fermée par %1").arg(m_settings.host)
             : m_socket->errorString());
}

void ImapClient::fail(const QString &error)
{
    m_queue.clear();
    dropSocket();
    Q_EMIT failed(tr("Mails : %1").arg(error));
}

QString ImapClient::serverText(const QByteArray &text) const
{
    QString out = MimeMessage::decodeHeader(text.left(300));
    if (!m_settings.password.isEmpty())
        out.replace(m_settings.password, QStringLiteral("•••"));
    return out;
}

void ImapClient::selectFolder(const QByteArray &rawName)
{
    m_folder = rawName;
    m_queue.removeIf([](const Command &c) { return c.kind == Kind::Examine || c.kind == Kind::Headers || c.kind == Kind::Message; });
    enqueue(Command{Kind::Examine, rawName, true});
}

void ImapClient::fetchMessage(quint32 uid)
{
    if (m_folder.isEmpty() || uid == 0)
        return;
    m_queue.removeIf([](const Command &c) { return c.kind == Kind::Message; });
    enqueue(Command{Kind::Message, m_folder, false, uid});
}

void ImapClient::enqueue(const Command &command)
{
    m_queue.append(command);
    if (m_state == State::Closed)
        connectToServer();
    else if (m_state == State::Ready)
        runNext();
}

void ImapClient::onReadyRead()
{
    if (m_state == State::Connecting)
        return;   // rien n'est lu avant la fin de la négociation
    if (m_state != State::Ready)
        m_timer->start(m_timeoutMs);
    m_buffer += m_socket->readAll();
    qsizetype used = 0;
    // Le traitement d'une réponse peut fermer la connexion, voire en ouvrir une autre.
    const QSslSocket *socket = m_socket;
    while (m_socket == socket) {
        if (used > 0) {
            m_buffer.remove(0, used);
            used = 0;
        }
        used = ImapParser::responseLength(m_buffer);
        if (used == 0)
            return;
        if (used < 0) {
            fail(tr("réponse trop longue de %1").arg(m_settings.host));
            return;
        }
        onResponse(m_buffer.left(used));
    }
}

void ImapClient::onResponse(const QByteArray &response)
{
    if (m_state == State::Greeting) {
        if (response.left(4).toUpper() == "* OK") {
            login();
        } else if (response.left(9).toUpper() == "* PREAUTH") {
            setState(State::Ready);
            runNext();
        } else {
            fail(tr("connexion refusée par %1 : %2").arg(m_settings.host, serverText(response.mid(2).trimmed())));
        }
        return;
    }
    if (response.startsWith('+')) {
        if (!m_continuation.isEmpty())
            m_socket->write(std::exchange(m_continuation, {}));
    } else if (response.startsWith("* ")) {
        onUntagged(response);
    } else if (m_state == State::Running && response.startsWith(QByteArray(m_tag + ' '))) {
        onTagged(response.mid(m_tag.size() + 1).trimmed());
    }
}

void ImapClient::onUntagged(const QByteArray &response)
{
    if (m_state != State::Running)
        return;
    const QList<ImapValue> values = ImapParser::parse(response);
    switch (m_current.kind) {
    case Kind::Login:
        break;
    case Kind::List:
        if (const auto folder = ImapParser::parseList(values); folder && m_folders.size() < MaxFolders)
            m_folders << *folder;
        break;
    case Kind::Examine:
        if (values.size() >= 3 && values[2].text.toUpper() == "EXISTS")
            m_exists = static_cast<int>(qMin(values[1].text.toUInt(), 0x7fffffffU));
        break;
    case Kind::Headers:
        // D'autres FETCH peuvent arriver d'eux-mêmes (drapeaux changés ailleurs) : sans corps.
        if (const auto fetch = ImapParser::parseFetch(values);
            fetch && fetch->uid != 0 && fetch->body && m_headers.size() < MaxMessages) {
            const MimeMessage message = MimeMessage::parse(*fetch->body);
            const bool seen = std::any_of(fetch->flags.cbegin(), fetch->flags.cend(), [](const QByteArray &flag) {
                return flag.compare("\\Seen", Qt::CaseInsensitive) == 0;
            });
            m_headers.append({fetch->sequence, {fetch->uid, message.from, message.subject, message.date, seen}});
        }
        break;
    case Kind::Message:
        if (const auto fetch = ImapParser::parseFetch(values); fetch && fetch->uid == m_current.uid && fetch->body) {
            m_body = *fetch->body;
            m_hasBody = true;
        }
        break;
    }
}

void ImapClient::onTagged(const QByteArray &response)
{
    const Command command = m_current;
    m_timer->stop();
    m_continuation.clear();
    if (response.left(2).toUpper() != "OK") {
        const qsizetype space = response.indexOf(' ');
        const QString reason = serverText(space < 0 ? response : response.mid(space + 1));
        if (command.kind == Kind::Login) {
            fail(tr("identification refusée : %1").arg(reason));
            return;
        }
        // Le reste de la file dépendait peut-être de cette commande (dossier non ouvert).
        m_queue.clear();
        setState(State::Ready);
        Q_EMIT failed(tr("Mails : %1").arg(reason));
        if (m_state == State::Ready)
            runNext();
        return;
    }
    setState(State::Ready);
    finishCommand(command);
    // Un signal a pu fermer la connexion ou lancer la commande suivante.
    if (m_state == State::Ready)
        runNext();
}

void ImapClient::finishCommand(const Command &command)
{
    switch (command.kind) {
    case Kind::Login:
        break;
    case Kind::List:
        Q_EMIT foldersListed(std::exchange(m_folders, {}));
        break;
    case Kind::Examine:
        m_examined = command.folder;
        if (!command.listAfter || command.folder != m_folder)
            break;
        if (m_exists == 0)
            Q_EMIT messagesListed(command.folder, {}, 0);
        else
            m_queue.prepend(Command{Kind::Headers, command.folder});
        break;
    case Kind::Headers: {
        if (command.folder != m_folder)
            break;   // un autre dossier a été choisi entre-temps
        std::sort(m_headers.begin(), m_headers.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
        QList<MailHeader> messages;
        for (const auto &[sequence, header] : std::as_const(m_headers))
            messages << header;
        m_headers.clear();
        Q_EMIT messagesListed(command.folder, messages, m_exists);
        break;
    }
    case Kind::Message:
        if (command.folder != m_folder)
            break;
        if (!m_hasBody) {
            Q_EMIT failed(tr("Mails : message introuvable (déplacé ou supprimé ailleurs)"));
            break;
        }
        const QByteArray body = std::exchange(m_body, {});
        Q_EMIT messageLoaded(command.uid, body, body.size() >= MaxMessageSize);
        break;
    }
}

void ImapClient::login()
{
    const QByteArray user = m_settings.user.toUtf8();
    const QByteArray password = m_settings.password.toUtf8();
    const auto isAscii = [](const QByteArray &text) {
        return std::all_of(text.cbegin(), text.cend(), [](char c) { return static_cast<uchar>(c) < 128; });
    };
    const auto quotedUser = ImapParser::quote(user);
    const auto quotedPassword = ImapParser::quote(password);
    if (!quotedUser || !quotedPassword) {
        fail(tr("mail.user ou mail.password contient un retour à la ligne"));
        return;
    }
    if (isAscii(user) && isAscii(password)) {
        send(Command{Kind::Login}, "LOGIN " + *quotedUser + ' ' + *quotedPassword);
        return;
    }
    // LOGIN n'accepte que l'ASCII : caractères accentués par SASL PLAIN, en UTF-8.
    const QByteArray credentials = QByteArray(1, '\0') + user + QByteArray(1, '\0') + password;
    m_continuation = credentials.toBase64() + "\r\n";
    send(Command{Kind::Login}, "AUTHENTICATE PLAIN");
}

void ImapClient::runNext()
{
    if (m_queue.isEmpty())
        return;
    Command command = m_queue.takeFirst();
    // Message après une reconnexion : son dossier est d'abord rouvert.
    if (command.kind == Kind::Message && m_examined != command.folder) {
        m_queue.prepend(command);
        command = Command{Kind::Examine, command.folder};
    }
    switch (command.kind) {
    case Kind::Login:
        break;   // envoyé à l'accueil du serveur, jamais mis en file
    case Kind::List:
        m_folders.clear();
        send(command, "LIST \"\" \"*\"");
        break;
    case Kind::Examine: {
        const auto name = ImapParser::quote(command.folder);
        if (!name) {
            m_queue.clear();
            Q_EMIT failed(tr("Mails : nom de dossier illisible"));
            return;
        }
        m_exists = 0;
        m_examined.clear();
        send(command, "EXAMINE " + *name);
        break;
    }
    case Kind::Headers:
        m_headers.clear();
        send(command, "FETCH " + QByteArray::number(qMax(1, m_exists - MaxMessages + 1)) + ':'
                          + QByteArray::number(m_exists)
                          + " (UID FLAGS BODY.PEEK[HEADER.FIELDS (FROM SUBJECT DATE)]<0.16384>)");
        break;
    case Kind::Message:
        m_hasBody = false;
        m_body.clear();
        send(command, "UID FETCH " + QByteArray::number(command.uid) + " (UID BODY.PEEK[]<0."
                          + QByteArray::number(MaxMessageSize) + ">)");
        break;
    }
}

void ImapClient::send(const Command &command, const QByteArray &line)
{
    m_current = command;
    m_tag = 'a' + QByteArray::number(++m_tagNumber);
    setState(State::Running);
    m_timer->start(m_timeoutMs);
    m_socket->write(m_tag + ' ' + line + "\r\n");
}
