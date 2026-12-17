#include "notebook/Vault.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThread>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

constexpr int Timeout = 60000;        // ms ; le calcul de la clé prend 0,1 à 1 s
constexpr int BusyTimeout = 1500;     // fermeture : fichier encore ouvert un instant
constexpr int WrongPasswordCode = 12; // gocryptfs(1), EXIT CODES

// Témoin chiffré, lu pour vérifier une clé de secours.
const QString Witness = QStringLiteral(".inkwell/coffre");
const QByteArray WitnessText = "Coffre du cahier Inkwell\n";

QString tr(const char *text)
{
    return QCoreApplication::translate("Vault", text);
}

struct Run
{
    int code = -1;        // -1 : pas lancé, tué ou trop long
    QByteArray output;
};

// capture faux : sorties vers /dev/null. Obligatoire pour un montage : gocryptfs reste en
// arrière-plan et mourrait en écrivant dans un tube fermé.
Run run(const QString &program, const QStringList &arguments, const QByteArray &input, bool capture)
{
    Run result;
    const QString path = QStandardPaths::findExecutable(program);
    if (path.isEmpty())
        return result;
    QProcess process;
    process.setWorkingDirectory(QDir::rootPath());   // ne garde aucun dossier occupé
    process.setStandardErrorFile(QProcess::nullDevice());
    if (!capture)
        process.setStandardOutputFile(QProcess::nullDevice());
    process.start(path, arguments);
    if (!process.waitForStarted())
        return result;
    process.write(input);
    process.closeWriteChannel();
    if (!process.waitForFinished(Timeout)) {
        process.kill();
        process.waitForFinished();
        return result;
    }
    if (process.exitStatus() == QProcess::NormalExit)
        result.code = process.exitCode();
    if (capture)
        result.output = process.readAllStandardOutput();
    return result;
}

QByteArray lines(const QStringList &secrets)
{
    QByteArray data;
    for (const QString &secret : secrets)
        data += secret.toUtf8() + '\n';
    return data;
}

// Type du système de fichiers monté exactement sur path ; vide : rien.
QByteArray mountedType(const QString &path)
{
    QFile file(QStringLiteral("/proc/self/mountinfo"));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QByteArray wanted = QFile::encodeName(path);
    wanted.replace('\\', "\\134").replace(' ', "\\040").replace('\t', "\\011").replace('\n', "\\012");
    QByteArray type;
    for (const QByteArray &line : file.readAll().split('\n')) {
        const QList<QByteArray> fields = line.split(' ');
        const qsizetype dash = fields.indexOf("-");
        if (fields.size() > 5 && fields.at(4) == wanted && dash > 0 && dash + 1 < fields.size())
            type = fields.at(dash + 1);   // le dernier monté couvre les autres
    }
    return type;
}

Vault::Result failed(const QString &error)
{
    return {Vault::Status::Failed, error};
}

Vault::Result missing()
{
    return failed(tr("gocryptfs n'est pas installé.\n\nsudo apt install gocryptfs"));
}

bool writeWitness(const QString &notes)
{
    const QString path = QDir(notes).filePath(Witness);
    if (QFile::exists(path))
        return true;
    QFile file(path);
    return QDir(notes).mkpath(QStringLiteral(".inkwell")) && file.open(QIODevice::WriteOnly | QIODevice::NewOnly)   // jamais à travers un lien
           && file.write(WitnessText) == WitnessText.size();
}

} // namespace

Vault::Vault(const QString &dir)
    : m_dir(dir)
{
    const QString runtime = QFileInfo(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)).canonicalFilePath();
    const QByteArray id = QCryptographicHash::hash(QFile::encodeName(dir), QCryptographicHash::Sha256).toHex().left(16);
    if (!runtime.isEmpty())
        m_runtimeDir = runtime + QStringLiteral("/inkwell-coffre-") + QString::fromLatin1(id);
    m_notesDir = m_runtimeDir + QStringLiteral("/cahier");
}

bool Vault::isVault(const QString &dir)
{
    return !dir.isEmpty() && QFileInfo(QDir(dir).filePath(QStringLiteral("gocryptfs.conf"))).isFile();
}

bool Vault::isAvailable()
{
    return !QStandardPaths::findExecutable(QStringLiteral("gocryptfs")).isEmpty()
           && !QStandardPaths::findExecutable(QStringLiteral("gocryptfs-xray")).isEmpty();
}

QString Vault::normalizedKey(const QString &text)
{
    static const QRegularExpression separators(QStringLiteral("[\\s-]"));
    static const QRegularExpression key(QStringLiteral("\\A[0-9a-f]{64}\\z"));
    const QString hex = QString(text).remove(separators).toLower();
    return key.match(hex).hasMatch() ? hex : QString();
}

QDateTime Vault::newestNote(const QString &dir)
{
    QDateTime newest;
    // Sans QDir::Hidden : l'état d'Inkwell change à chaque ouverture.
    for (QDirIterator it(dir, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories); it.hasNext();) {
        const QDateTime date = it.nextFileInfo().lastModified();
        if (!newest.isValid() || date > newest)
            newest = date;
    }
    return newest;
}

Vault::State Vault::state() const
{
    if (mountedType(m_notesDir) != "fuse.gocryptfs")
        return State::Closed;
    struct stat info {};
    return ::stat(QFile::encodeName(m_notesDir).constData(), &info) == 0 ? State::Open : State::Dead;
}

Vault::Result Vault::create(const QString &dir, const QString &password, QString *key)
{
    if (!isAvailable())
        return missing();
    if (!QDir().mkpath(dir) || !QDir(dir).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot))
        return failed(tr("Un coffre se crée dans un dossier vide : %1").arg(dir));
    QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    const auto undo = [&dir] {   // le dossier était vide : tout vient d'ici
        QFile::remove(QDir(dir).filePath(QStringLiteral("gocryptfs.conf")));
        QFile::remove(QDir(dir).filePath(QStringLiteral("gocryptfs.diriv")));
    };
    if (run(QStringLiteral("gocryptfs"), {QStringLiteral("-init"), QStringLiteral("-q"), QStringLiteral("--"), dir},
            lines({password}), false).code != 0) {
        undo();
        return failed(tr("gocryptfs n'a pas pu créer le coffre dans %1").arg(dir));
    }
    const Run dump = run(QStringLiteral("gocryptfs-xray"),
                         {QStringLiteral("-dumpmasterkey"), QDir(dir).filePath(QStringLiteral("gocryptfs.conf"))},
                         lines({password}), true);
    *key = normalizedKey(QString::fromLatin1(dump.output));
    if (dump.code != 0 || key->isEmpty()) {
        undo();
        return failed(tr("Clé de secours illisible"));
    }
    return {};
}

Vault::Result Vault::mount(const QStringList &options, const QString &secret)
{
    if (!isAvailable())
        return missing();
    if (m_runtimeDir.isEmpty())
        return failed(tr("Dossier d'exécution introuvable (XDG_RUNTIME_DIR)"));
    const QByteArray point = QFile::encodeName(m_notesDir);
    ::mkdir(QFile::encodeName(m_runtimeDir).constData(), 0700);
    ::mkdir(point.constData(), 0700);
    ::chmod(point.constData(), 0700);   // fusermount veut pouvoir y écrire
    const int fd = ::open(point.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    struct stat info {};
    if (fd < 0 || ::fstat(fd, &info) != 0 || info.st_uid != ::getuid()) {
        if (fd >= 0)
            ::close(fd);
        return failed(tr("Dossier inutilisable : %1").arg(m_notesDir));
    }
    const int code = run(QStringLiteral("gocryptfs"),
                         QStringList{QStringLiteral("-q"), QStringLiteral("-nosyslog"), QStringLiteral("-nodev"),
                                     QStringLiteral("-nosuid"), QStringLiteral("-noexec"),
                                     QStringLiteral("-fsname=inkwell")}
                             + options + QStringList{QStringLiteral("--"), m_dir, m_notesDir},
                         lines({secret}), false).code;
    // Le dossier caché dessous passe en lecture seule : coffre refermé, rien ne s'y écrit en clair.
    ::fchmod(fd, 0500);
    ::close(fd);
    if (code == WrongPasswordCode)
        return {Status::WrongPassword, tr("Mot de passe incorrect")};
    if (code != 0 || state() != State::Open)
        return failed(tr("gocryptfs n'a pas pu ouvrir le coffre (code %1)").arg(code));
    return {};
}

Vault::Result Vault::open(const QString &password, int idleMinutes)
{
    switch (state()) {
    case State::Open:
        return {};
    case State::Dead:
        close();
        break;
    case State::Closed:
        break;
    }
    QStringList options;
    if (idleMinutes > 0)
        options << QStringLiteral("-idle=%1m").arg(idleMinutes);
    const Result result = mount(options, password);
    if (result)
        writeWitness(m_notesDir);
    return result;
}

Vault::Result Vault::close(bool *lazy)
{
    if (lazy)
        *lazy = false;
    const auto unmount = [this](const QString &option) {
        const QString tool = QStandardPaths::findExecutable(QStringLiteral("fusermount3")).isEmpty()
                                 ? QStringLiteral("fusermount") : QStringLiteral("fusermount3");
        return run(tool, {option, QStringLiteral("--"), m_notesDir}, {}, false).code == 0;
    };
    QElapsedTimer clock;
    clock.start();
    while (state() != State::Closed) {
        if (unmount(QStringLiteral("-u")))
            continue;
        if (clock.elapsed() < BusyTimeout) {
            QThread::msleep(100);
            continue;
        }
        if (!unmount(QStringLiteral("-uz")))
            return failed(tr("Le coffre n'a pas pu être refermé : %1").arg(m_notesDir));
        if (lazy)
            *lazy = true;
    }
    return {};
}

// --- Mot de passe ---------------------------------------------------------------

Vault::Result Vault::setPassword(const QStringList &options, const QString &secret, const QString &password)
{
    const int code = run(QStringLiteral("gocryptfs"),
                         QStringList{QStringLiteral("-passwd"), QStringLiteral("-q")} + options
                             + QStringList{QStringLiteral("--"), m_dir},
                         lines({secret, password}), false).code;
    if (code == WrongPasswordCode)
        return {Status::WrongPassword, tr("Mot de passe incorrect")};
    const QString conf = QDir(m_dir).filePath(QStringLiteral("gocryptfs.conf"));
    if (code != 0
        || run(QStringLiteral("gocryptfs-xray"), {QStringLiteral("-dumpmasterkey"), conf}, lines({password}), true).code != 0)
        return failed(tr("Le mot de passe n'a pas pu être changé"));
    // Copie laissée par gocryptfs : l'ancien mot de passe l'ouvrirait encore.
    QFile::remove(conf + QStringLiteral(".bak"));
    return {};
}

Vault::Result Vault::changePassword(const QString &old, const QString &password)
{
    return isAvailable() ? setPassword({}, old, password) : missing();
}

bool Vault::checkKey(const QString &key, QString *error)
{
    if (close().status != Status::Ok)
        return false;
    const Result opened = mount({QStringLiteral("-ro"), QStringLiteral("-masterkey=stdin")}, key);
    if (!opened) {
        *error = opened.error;
        return false;
    }
    QFile witness(QDir(m_notesDir).filePath(Witness));
    const bool ok = witness.open(QIODevice::ReadOnly) && witness.readAll() == WitnessText;
    witness.close();
    close();
    if (!ok)
        *error = tr("Cette clé de secours n'est pas celle du coffre");
    return ok;
}

Vault::Result Vault::resetPassword(const QString &key, const QString &password)
{
    if (!isAvailable())
        return missing();
    const QString hex = normalizedKey(key);
    if (hex.isEmpty())
        return {Status::WrongPassword, tr("Une clé de secours compte 64 caractères, de 0 à 9 et de a à f")};
    QString error;
    if (!checkKey(hex, &error))
        return {Status::WrongPassword, error};
    return setPassword({QStringLiteral("-masterkey=stdin")}, hex, password);
}
