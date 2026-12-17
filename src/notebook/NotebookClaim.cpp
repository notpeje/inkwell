#include "notebook/NotebookClaim.h"

#include <QDir>
#include <QFile>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUuid>

#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

const QByteArray Request = "cahier\n";
const QByteArray No = "non\n";

// Chemin de la socket nommée dans le verrou ; vide si le nom n'est pas l'un des nôtres (le
// fichier vient du cahier, qui a pu être copié d'ailleurs).
QString socketPath(const QString &name)
{
    static const QRegularExpression ours(QStringLiteral("\\Ainkwell-[0-9a-f]{32}\\z"));
    if (!ours.match(name).hasMatch())
        return {};
    return QDir(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)).filePath(name);
}

QString readName(int fd)
{
    char buffer[64];
    const ssize_t size = ::pread(fd, buffer, sizeof buffer, 0);
    return size > 0 ? QString::fromLatin1(buffer, size) : QString();
}

// path désigne-t-il toujours le fichier ouvert ?
bool sameFile(int fd, const QString &path)
{
    struct stat opened {}, named {};
    return ::fstat(fd, &opened) == 0 && ::lstat(QFile::encodeName(path).constData(), &named) == 0
           && opened.st_dev == named.st_dev && opened.st_ino == named.st_ino;
}

} // namespace

NotebookClaim::NotebookClaim(QObject *parent)
    : QObject(parent)
    , m_retry(new QTimer(this))
{
    m_retry->setInterval(RetryDelay);
    connect(m_retry, &QTimer::timeout, this, &NotebookClaim::retry);
}

NotebookClaim::~NotebookClaim()
{
    release();
}

bool NotebookClaim::isPending() const
{
    return m_retry->isActive();
}

bool NotebookClaim::isHeld() const
{
    return m_fd >= 0 && sameFile(m_fd, m_path);
}

NotebookClaim::Lock NotebookClaim::tryLock()
{
    // Non hérité par les programmes lancés : un terminal ne doit pas garder le cahier.
    const int fd = ::open(QFile::encodeName(m_path).constData(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0)
        return Lock::Failed;
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        const bool busy = errno == EWOULDBLOCK;
        ::close(fd);
        return busy ? Lock::Busy : Lock::Failed;
    }
    if (!sameFile(fd, m_path)) {   // remplacé entre l'ouverture et le verrou
        ::close(fd);
        return Lock::Busy;
    }
    m_fd = fd;
    // Socket laissée par un tenant mort.
    const QString old = socketPath(readName(fd));
    if (!old.isEmpty())
        QLocalServer::removeServer(old);
    listen();
    return Lock::Taken;
}

bool NotebookClaim::acquire(const QString &stateDir)
{
    release();
    ++m_request;
    m_path = QDir(stateDir).filePath(QStringLiteral("lock"));
    if (!QDir().mkpath(stateDir)) {
        refuse(Refusal::Error);
        return false;
    }
    switch (tryLock()) {
    case Lock::Taken:
        return true;
    case Lock::Failed:
        refuse(Refusal::Error);
        return false;
    case Lock::Busy:
        break;
    }
    m_since.start();
    m_retry->start();
    ask();
    return false;
}

bool NotebookClaim::force(const QString &stateDir)
{
    QFile::remove(QDir(stateDir).filePath(QStringLiteral("lock")));
    return acquire(stateDir);
}

void NotebookClaim::release()
{
    m_retry->stop();
    if (m_socket)
        m_socket.release()->deleteLater();   // peut être l'émetteur du signal en cours
    m_server.reset();
    if (m_fd >= 0)
        ::close(m_fd);   // rend le verrou ; le fichier reste
    m_fd = -1;
}

// --- Demande --------------------------------------------------------------------

void NotebookClaim::retry()
{
    switch (tryLock()) {
    case Lock::Taken:
        m_retry->stop();
        if (m_socket)
            m_socket.release()->deleteLater();
        Q_EMIT granted();
        return;
    case Lock::Failed:
        refuse(Refusal::Error);
        return;
    case Lock::Busy:
        break;
    }
    if (m_since.elapsed() > AnswerTimeout)
        refuse(Refusal::NoAnswer);
    else if (!m_socket || m_socket->state() == QLocalSocket::UnconnectedState)
        ask();   // nom pas encore écrit, ou cahier passé entre-temps à une autre fenêtre
}

void NotebookClaim::ask()
{
    QFile file(m_path);
    const QString path = file.open(QIODevice::ReadOnly) ? socketPath(QString::fromLatin1(file.read(64))) : QString();
    if (path.isEmpty())
        return;
    if (m_socket)
        m_socket.release()->deleteLater();
    m_socket = std::make_unique<QLocalSocket>();
    QLocalSocket *socket = m_socket.get();
    connect(socket, &QLocalSocket::connected, this, [socket] { socket->write(Request); });
    connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
        if (socket == m_socket.get() && socket->peek(No.size()) == No)
            refuse(Refusal::Kept);
    });
    socket->connectToServer(path);
}

void NotebookClaim::refuse(Refusal reason)
{
    release();
    Q_EMIT refused(reason);
}

// --- Tenant ---------------------------------------------------------------------

void NotebookClaim::listen()
{
    const QString name = QStringLiteral("inkwell-") + QUuid::createUuid().toString(QUuid::Id128);
    m_server = std::make_unique<QLocalServer>();
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    connect(m_server.get(), &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = m_server ? m_server->nextPendingConnection() : nullptr) {
            connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QLocalSocket::readyRead, this, [this, socket] { answer(socket); });
            if (socket->bytesAvailable() > 0)
                answer(socket);
        }
    });
    // Sans socket, le verrou protège encore : les autres fenêtres verront « pas de réponse ».
    const QByteArray data = m_server->listen(socketPath(name)) ? name.toLatin1() : QByteArray();
    if (::ftruncate(m_fd, 0) != 0 || ::pwrite(m_fd, data.constData(), static_cast<size_t>(data.size()), 0) != data.size())
        m_server.reset();
}

void NotebookClaim::answer(QLocalSocket *socket)
{
    if (socket->peek(Request.size()) != Request) {
        if (socket->bytesAvailable() >= Request.size())
            socket->abort();
        return;
    }
    socket->readAll();
    if (m_yield && !m_yield()) {
        socket->write(No);
        socket->flush();
        return;
    }
    // Après le retour au code de la socket, que release() détruit avec le serveur. Sauf si le
    // cahier a été redemandé ici entre-temps : le nouveau verrou n'est pas celui qu'on cède.
    QMetaObject::invokeMethod(
        this, [this, request = m_request] {
            if (request == m_request)
                release();
        },
        Qt::QueuedConnection);
}
