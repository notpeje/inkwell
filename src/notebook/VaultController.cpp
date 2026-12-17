#include "notebook/VaultController.h"

#include "notebook/Keyring.h"
#include "notebook/VaultArchive.h"

#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QTimer>
#include <QWidget>

#include <ctime>

namespace {

class WaitCursor
{
public:
    WaitCursor() { QApplication::setOverrideCursor(Qt::WaitCursor); }
    ~WaitCursor() { QApplication::restoreOverrideCursor(); }
    Q_DISABLE_COPY_MOVE(WaitCursor)
};

qint64 bootSeconds()
{
    timespec now {};
    ::clock_gettime(CLOCK_BOOTTIME, &now);
    return now.tv_sec;
}

// Trace, dans le coffre, d'un mot de passe confié au trousseau.
QString keyringMark(const Vault &vault)
{
    return QDir(vault.notesDir()).filePath(QStringLiteral(".inkwell/trousseau"));
}

QString shown(const QDateTime &date)
{
    return date.isValid() ? QLocale().toString(date, QLocale::ShortFormat) : VaultController::tr("aucune note");
}

// Copie fidèle (contenu relu, dates gardées) ; les liens symboliques sont laissés de côté.
bool copyTree(const QString &from, const QString &to, QString *error)
{
    const QDir source(from), target(to);
    for (QDirIterator it(from, QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
         it.hasNext();) {
        const QFileInfo info = it.nextFileInfo();
        const QString name = source.relativeFilePath(info.filePath());
        if (name == QLatin1String(".inkwell/lock"))
            continue;
        const QString path = target.filePath(name);
        if (info.isSymLink() || (!info.isFile() && !info.isDir())) {
            *error = VaultController::tr("%1 est un lien ou un fichier spécial : à déplacer d'abord").arg(name);
            return false;
        }
        if (info.isDir()) {
            if (!target.mkpath(name)) {
                *error = VaultController::tr("Impossible de créer %1").arg(name);
                return false;
            }
            continue;
        }
        target.mkpath(QFileInfo(name).path());
        QFile in(info.filePath()), out(path);
        bool ok = in.open(QIODevice::ReadOnly) && out.open(QIODevice::WriteOnly);
        while (ok && !in.atEnd()) {
            const QByteArray block = in.read(1 << 20);
            ok = !block.isEmpty() && out.write(block) == block.size();
        }
        ok = ok && out.flush() && out.setFileTime(info.lastModified(), QFileDevice::FileModificationTime);
        out.close();
        ok = ok && out.open(QIODevice::ReadOnly) && in.seek(0);
        while (ok && !in.atEnd())
            ok = in.read(1 << 20) == out.read(1 << 20);
        if (!ok || !out.atEnd()) {
            *error = VaultController::tr("Copie impossible : %1").arg(name);
            return false;
        }
    }
    return true;
}

} // namespace

VaultController::VaultController(QWidget *window)
    : QObject(window)
    , m_window(window)
    , m_prompts(VaultPrompts::dialogs(window))
    , m_timer(new QTimer(this))
    , m_clock(bootSeconds)
{
    m_timer->setInterval(CheckInterval);
    connect(m_timer, &QTimer::timeout, this, &VaultController::checkIdle);
}

VaultController::~VaultController()
{
    leave();
}

void VaultController::attach(const QString &dir)
{
    if (m_vault && m_vault->dir() == dir && m_presence.isJoined() && Vault::isVault(dir))
        return;
    leave();
    if (!Vault::isVault(dir))
        return;
    m_vault.emplace(dir);
    bool alone = false;
    if (!m_presence.join(m_vault->runtimeDir(), &alone))
        return;   // redemandé à l'ouverture
    if (alone) {
        // Personne d'autre, et pourtant ouvert (ou cassé) : reste d'un plantage.
        if (m_vault->state() != Vault::State::Closed)
            lock();
        m_presence.share();
    }
}

void VaultController::leave()
{
    watch(nullptr);
    if (m_vault && m_presence.isLast())
        m_vault->close();
    m_presence.leave();
    m_vault.reset();
}

// --- Ouverture ------------------------------------------------------------------

bool VaultController::open()
{
    if (!m_vault)
        return true;
    if (isOpen())
        return true;
    if (!Vault::isAvailable()) {
        Q_EMIT errorOccurred(tr("Coffre du cahier"), tr("Le cahier est chiffré, et gocryptfs n'est pas installé :\n\n"
                                                        "sudo apt install gocryptfs"));
        return false;
    }
    QString password;
    bool opened = false;
    if (m_settings.keyring) {
        if (!Keyring::isAvailable()) {
            Q_EMIT message(tr("notebook.keyring : secret-tool manque (sudo apt install libsecret-tools)"));
        } else if (password = Keyring::load(keyringId()); !password.isEmpty()) {
            const WaitCursor wait;
            opened = bool(m_vault->open(password, m_settings.lockAfterMinutes));
        }
    }
    if (!opened && !askAndOpen(&*m_vault, tr("Mot de passe du cahier"), m_settings.lockAfterMinutes, &password))
        return false;
    updateKeyring(password);
    return true;
}

bool VaultController::askAndOpen(Vault *vault, const QString &text, int idleMinutes, QString *password)
{
    QString error;
    for (;;) {
        const auto answer = m_prompts.password(text, error);
        if (!answer)
            return false;
        if (answer->forgotten) {
            if (!rescue(vault, password))
                return false;
        } else {
            *password = answer->password;
        }
        Vault::Result result;
        {
            const WaitCursor wait;
            result = vault->open(*password, idleMinutes);
        }
        if (result)
            return true;
        if (result.status == Vault::Status::Failed) {
            Q_EMIT errorOccurred(tr("Coffre du cahier"), result.error);
            return false;
        }
        error = result.error;
    }
}

bool VaultController::rescue(Vault *vault, QString *password)
{
    QString error;
    for (;;) {
        const auto key = m_prompts.rescueKey(error);
        if (!key)
            return false;
        if (Vault::normalizedKey(*key).isEmpty()) {
            error = tr("Une clé de secours compte 64 caractères, de 0 à 9 et de a à f");
            continue;
        }
        const auto fresh = m_prompts.newPassword(tr("Nouveau mot de passe du cahier"));
        if (!fresh)
            return false;
        const WaitCursor wait;
        const Vault::Result result = vault->resetPassword(*key, *fresh);
        if (result) {
            *password = *fresh;
            return true;
        }
        error = result.error;
    }
}

bool VaultController::lock()
{
    if (!m_vault)
        return true;
    bool lazy = false;
    const Vault::Result result = m_vault->close(&lazy);
    if (!result)
        Q_EMIT errorOccurred(tr("Coffre du cahier"), result.error);
    else if (lazy)
        Q_EMIT message(tr("Coffre refermé, mais un programme y garde un fichier ouvert"));
    return bool(result);
}

bool VaultController::create(const QString &dir, QString *error)
{
    error->clear();
    if (!Vault::isAvailable()) {
        *error = tr("gocryptfs n'est pas installé (sudo apt install gocryptfs)");
        return false;
    }
    const auto password = m_prompts.newPassword(
        tr("Mot de passe du cahier. Il sera demandé à la première ouverture, puis après chaque verrouillage."));
    if (!password)
        return false;
    QString key;
    Vault::Result result;
    {
        const WaitCursor wait;
        result = Vault::create(dir, *password, &key);
        if (result) {
            leave();
            m_vault.emplace(QFileInfo(dir).canonicalFilePath());
            bool alone = false;
            if (m_presence.join(m_vault->runtimeDir(), &alone))
                m_presence.share();
            // Écrit aussi le témoin qui permettra de vérifier la clé de secours.
            result = m_vault->open(*password, m_settings.lockAfterMinutes);
        }
    }
    if (!result) {
        *error = result.error;
        return false;
    }
    m_prompts.showKey(key);
    updateKeyring(*password);
    return true;
}

void VaultController::changePassword()
{
    if (!m_vault)
        return;
    QString error;
    for (;;) {
        const auto old = m_prompts.password(tr("Mot de passe actuel"), error);
        if (!old)
            return;
        if (old->forgotten) {
            Q_EMIT message(tr("Mot de passe oublié : verrouiller le cahier, puis le rouvrir avec la clé de secours"));
            return;
        }
        const auto fresh = m_prompts.newPassword(tr("Nouveau mot de passe du cahier"));
        if (!fresh)
            return;
        const WaitCursor wait;
        const Vault::Result result = m_vault->changePassword(old->password, *fresh);
        if (result) {
            updateKeyring(*fresh);
            Q_EMIT message(tr("Mot de passe changé ; les fichiers exportés avant gardent l'ancien"));
            return;
        }
        if (result.status == Vault::Status::Failed) {
            Q_EMIT errorOccurred(tr("Coffre du cahier"), result.error);
            return;
        }
        error = result.error;
    }
}

// --- Trousseau ------------------------------------------------------------------

QString VaultController::keyringId() const
{
    return m_vault->dir();
}

void VaultController::updateKeyring(const QString &password)
{
    const QString mark = keyringMark(*m_vault);
    if (m_settings.keyring) {
        if (!Keyring::isAvailable() || Keyring::load(keyringId()) == password)
            return;
        QFile file(mark);
        // NewOnly : jamais à travers un lien.
        if ((!file.exists() && !file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) || !Keyring::store(keyringId(), password))
            Q_EMIT message(tr("Le trousseau n'a pas retenu le mot de passe"));
    } else if (QFile::exists(mark)) {   // option retirée : rien ne doit rester
        Keyring::clear(keyringId());
        QFile::remove(mark);
    }
}

// --- Un seul fichier ------------------------------------------------------------

void VaultController::exportTo(const QString &file)
{
    if (!isOpen())
        return;
    const QDateTime newest = Vault::newestNote(m_vault->notesDir());
    const QFileInfo existing(file);
    // 2 s : précision des dates sur une clé USB en FAT.
    if (existing.exists() && newest.isValid() && existing.lastModified() > newest.addSecs(2)
        && !m_prompts.confirm(tr("Ce fichier semble plus récent que le cahier.\n\nFichier : %1\nCahier : %2\n\nLe remplacer ?")
                                  .arg(shown(existing.lastModified()), shown(newest)),
                              tr("Remplacer")))
        return;
    QString error;
    if (VaultArchive::write(m_vault->dir(), file, newest, m_window, &error))
        Q_EMIT message(tr("Coffre copié dans %1").arg(file));
    else if (!error.isEmpty())
        Q_EMIT errorOccurred(tr("Exporter le coffre"), error);
}

bool VaultController::importFrom(const QString &file, const QString &dir, const QDateTime &newest)
{
    const QString title = tr("Importer un coffre");
    if (!Vault::isAvailable()) {
        Q_EMIT errorOccurred(title, tr("gocryptfs n'est pas installé (sudo apt install gocryptfs)"));
        return false;
    }
    QString error;
    QDir().mkpath(QFileInfo(dir).absolutePath());
    const QString stage = VaultArchive::extract(file, dir, m_window, &error);
    if (stage.isEmpty()) {
        if (!error.isEmpty())
            Q_EMIT errorOccurred(title, error);
        return false;
    }
    // Ouvert avant de remplacer quoi que ce soit : archive entière, mot de passe connu.
    Vault incoming(stage);
    QString password;
    bool ok = askAndOpen(&incoming, tr("Mot de passe du coffre importé"), 1, &password);
    if (ok) {
        const QDateTime date = Vault::newestNote(incoming.notesDir());
        ok = bool(incoming.close());
        const bool replaces = QFileInfo::exists(dir)
                              && !QDir(dir).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
        const bool older = newest.isValid() && (!date.isValid() || newest > date.addSecs(2));
        if (ok && replaces) {
            ok = m_prompts.confirm(
                (older ? tr("Attention : le cahier actuel est plus récent que ce fichier.\n\n") : QString())
                    + tr("Dernière note du fichier : %1\nDernière note du cahier actuel : %2\n\nRemplacer le cahier ? "
                         "L'actuel sera gardé à côté, dans un autre dossier.")
                          .arg(shown(date), newest.isValid() ? shown(newest) : tr("inconnue (cahier verrouillé)")),
                tr("Remplacer"));
            const QString kept = dir + QStringLiteral(".ancien-")
                                 + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
            if (ok) {
                leave();
                if (QDir().rename(dir, kept))
                    Q_EMIT message(tr("Ancien cahier gardé dans %1").arg(kept));
                else
                    ok = false, error = tr("Impossible de déplacer %1").arg(dir);
            }
            if (ok && !QDir().rename(stage, dir)) {
                QDir().rename(kept, dir);
                ok = false, error = tr("Impossible d'écrire %1").arg(dir);
            }
        } else if (ok) {
            QDir().rmdir(dir);   // vide, ou absent
            if (!QDir().rename(stage, dir))
                ok = false, error = tr("Impossible d'écrire %1").arg(dir);
        }
    }
    if (!ok) {
        incoming.close();
        QDir(stage).removeRecursively();   // notre copie, pas l'archive
        if (!error.isEmpty())
            Q_EMIT errorOccurred(title, error);
        return false;
    }
    return true;
}

QString VaultController::encryptCopy(const QString &dir)
{
    const QString title = tr("Chiffrer le cahier");
    const QString target = dir + QStringLiteral("-coffre");
    if (QFileInfo::exists(target)) {
        Q_EMIT errorOccurred(title, tr("%1 existe déjà").arg(target));
        return {};
    }
    QString error;
    if (!create(target, &error)) {
        if (!error.isEmpty())
            Q_EMIT errorOccurred(title, error);
        return {};
    }
    if (open()) {
        const WaitCursor wait;
        if (copyTree(dir, m_vault->notesDir(), &error))
            return m_vault->dir();
    }
    // Le cahier en clair n'a pas bougé : seule la copie commencée s'en va.
    leave();
    QDir(target).removeRecursively();
    if (!error.isEmpty())
        Q_EMIT errorOccurred(title, error);
    return {};
}

// --- Inactivité -----------------------------------------------------------------

void VaultController::watch(QWidget *space)
{
    const bool active = space && m_vault;
    if (active && !m_space)
        qApp->installEventFilter(this);
    else if (!active)
        qApp->removeEventFilter(this);
    m_space = active ? space : nullptr;
    m_lastUse = m_clock();
    if (active)
        m_timer->start();
    else
        m_timer->stop();
}

bool VaultController::isIdle() const
{
    return m_settings.lockAfterMinutes > 0 && m_clock() - m_lastUse >= qint64(m_settings.lockAfterMinutes) * 60;
}

void VaultController::checkIdle()
{
    if (!m_space)
        return;
    if (isIdle())
        Q_EMIT idle();
    else   // gocryptfs aussi compte : lui montrer que le cahier sert encore
        QFileInfo::exists(m_vault->notesDir() + QStringLiteral("/.inkwell/coffre"));
}

bool VaultController::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::KeyPress:
    case QEvent::MouseButtonPress:
    case QEvent::MouseMove:
    case QEvent::Wheel:
        // Au réveil de l'ordinateur, la première touche ne doit pas rouvrir le délai.
        if (m_space && m_space->isVisible() && !isIdle())
            m_lastUse = m_clock();
        break;
    default:
        break;
    }
    return QObject::eventFilter(watched, event);
}
