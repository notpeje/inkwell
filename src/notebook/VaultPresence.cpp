#include "notebook/VaultPresence.h"

#include <QElapsedTimer>
#include <QFile>
#include <QThread>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

bool VaultPresence::join(const QString &dir, bool *alone)
{
    leave();
    *alone = false;
    if (dir.isEmpty())
        return false;
    ::mkdir(QFile::encodeName(dir).constData(), 0700);
    m_fd = ::open(QFile::encodeName(dir + QStringLiteral("/fenetres")).constData(),
                  O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (m_fd < 0)
        return false;
    QElapsedTimer clock;
    clock.start();
    do {
        if (::flock(m_fd, LOCK_EX | LOCK_NB) == 0) {
            *alone = true;
            return true;
        }
        if (::flock(m_fd, LOCK_SH | LOCK_NB) == 0)
            return true;
        QThread::msleep(20);
    } while (clock.elapsed() < JoinTimeout);
    leave();
    return false;
}

void VaultPresence::share()
{
    if (m_fd >= 0)
        ::flock(m_fd, LOCK_SH);
}

bool VaultPresence::isLast()
{
    // Un échec fait perdre le verrou partagé : sans importance, cette fenêtre s'en va.
    return m_fd >= 0 && ::flock(m_fd, LOCK_EX | LOCK_NB) == 0;
}

void VaultPresence::leave()
{
    if (m_fd >= 0)
        ::close(m_fd);
    m_fd = -1;
}
