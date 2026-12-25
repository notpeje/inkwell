#include "notebook/NotebookArchive.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QProcessEnvironment>
#include <QProgressDialog>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QTemporaryFile>

#include <algorithm>
#include <cstdio>
#include <unistd.h>

namespace {

const QString StateName = QStringLiteral(".inkwell");   // NotebookSpace::stateDir

QString gpgProgram()
{
    return QStandardPaths::findExecutable(QStringLiteral("gpg"));
}

// Options communes à gpg : sans question, phrase de passe sur l'entrée standard, jamais
// gardée par gpg-agent.
QStringList gpgOptions()
{
    return {QStringLiteral("--batch"),          QStringLiteral("--yes"),
            QStringLiteral("--quiet"),          QStringLiteral("--no-symkey-cache"),
            QStringLiteral("--pinentry-mode"),  QStringLiteral("loopback"),
            QStringLiteral("--passphrase-fd"),  QStringLiteral("0")};
}

struct Run
{
    bool ok = false;
    bool canceled = false;
    QString stderrText;
};

// Lance program avec une jauge annulable ; input est écrit sur son entrée standard, puis fermée.
Run run(const QString &program, const QStringList &arguments, const QByteArray &input, const QString &label,
        QWidget *parent)
{
    Run result;
    QProcess process;
    process.setWorkingDirectory(QDir::rootPath());
    // Messages en anglais, pour reconnaître une phrase de passe fausse.
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process.setProcessEnvironment(env);
    QProgressDialog progress(label, QCoreApplication::translate("NotebookArchive", "Annuler"), 0, 0, parent);
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setMinimumDuration(400);
    progress.setValue(0);
    QEventLoop loop;
    QObject::connect(&process, &QProcess::finished, &loop, &QEventLoop::quit);
    QObject::connect(&process, &QProcess::errorOccurred, &loop, [&loop](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            loop.quit();
    });
    QObject::connect(&progress, &QProgressDialog::canceled, &process, [&] {
        result.canceled = true;
        process.kill();
    });
    process.start(program, arguments, QIODevice::ReadWrite);
    if (process.waitForStarted(5000)) {
        if (!input.isEmpty())
            process.write(input);
        process.closeWriteChannel();
        if (process.state() != QProcess::NotRunning)
            loop.exec();
    }
    result.stderrText = QString::fromLocal8Bit(process.readAllStandardError()).trimmed().left(500);
    result.ok = !result.canceled && process.error() != QProcess::FailedToStart
                && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    return result;
}

QByteArray passphraseInput(const QString &passphrase)
{
    return passphrase.toUtf8() + '\n';
}

bool runTar(const QStringList &arguments, const QString &label, QWidget *parent, QString *error)
{
    const QString tar = QStandardPaths::findExecutable(QStringLiteral("tar"));
    if (tar.isEmpty()) {
        *error = QCoreApplication::translate("NotebookArchive", "tar n'est pas installé");
        return false;
    }
    const Run r = run(tar, arguments, {}, label, parent);
    if (r.canceled)
        error->clear();   // voulu : rien à dire
    else if (!r.ok)
        *error = r.stderrText.isEmpty() ? QCoreApplication::translate("NotebookArchive", "tar a échoué") : r.stderrText;
    return r.ok;
}

// Fichier temporaire vide (0600) à partir de pattern ; son nom, ou vide.
QString reserve(QTemporaryFile &file, const QString &pattern, QString *error)
{
    file.setFileTemplate(pattern);
    if (!file.open()) {
        *error = file.errorString();
        return {};
    }
    file.close();   // le nom reste réservé jusqu'à la destruction
    return file.fileName();
}

// Tout ce qui n'est ni un fichier ni un dossier (lien, tube, périphérique) sous root, en chemin
// relatif ; skipState : sans l'état d'Inkwell. Vide s'il n'y en a pas.
QString oddEntry(const QString &root, bool skipState)
{
    const QDir base(root);
    for (QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                         QDirIterator::Subdirectories); it.hasNext();) {
        const QFileInfo info = it.nextFileInfo();
        const QString relative = base.relativeFilePath(info.filePath());
        if (skipState && (relative == StateName || relative.startsWith(StateName + QLatin1Char('/'))))
            continue;
        if (info.isSymLink() || (!info.isFile() && !info.isDir()))
            return relative;
    }
    return {};
}

} // namespace

QString NotebookArchive::workDir(const QString &dir)
{
    return QDir(dir).filePath(StateName);
}

QString NotebookArchive::firstOddEntry(const QString &dir)
{
    return oddEntry(dir, true);
}

qint64 NotebookArchive::importLimit(const QString &dir)
{
    // Le cahier peut ne pas exister encore : son dossier parent est sur le même disque.
    QStorageInfo storage(QFileInfo(dir).absolutePath());
    storage.refresh();
    if (!storage.isValid())
        return 0;
    const qint64 free = storage.bytesAvailable();
    const qint64 margin = std::max<qint64>(free / 10, 256LL * 1024 * 1024);
    return std::max<qint64>(0, (free - margin) / 2);   // le tar, puis ses fichiers
}

bool NotebookArchive::isAvailable()
{
    return !gpgProgram().isEmpty();
}

QDateTime NotebookArchive::newestNote(const QString &dir)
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

bool NotebookArchive::write(const QString &dir, const QString &file, const QString &passphrase,
                            const QDateTime &newest, QWidget *parent, QString *error)
{
    error->clear();
    const QString gpg = gpgProgram();
    if (gpg.isEmpty()) {
        *error = QCoreApplication::translate("NotebookArchive", "gpg n'est pas installé (sudo apt install gnupg)");
        return false;
    }
    const QString folder = QFileInfo(QFileInfo(file).absolutePath()).canonicalFilePath();
    if (folder == dir || folder.startsWith(dir + QLatin1Char('/'))) {
        *error = QCoreApplication::translate("NotebookArchive", "L'export ne peut pas être dans le cahier lui-même");
        return false;
    }
    if (const QString odd = firstOddEntry(dir); !odd.isEmpty()) {
        *error = QCoreApplication::translate("NotebookArchive", "Le cahier contient « %1 », qui n'est ni un fichier ni un dossier (lien symbolique ?). "
                    "Le retirer ou le remplacer par une copie avant d'exporter : l'import le refuserait.")
                     .arg(odd);
        return false;
    }
    // Tar en clair dans le cahier (disque chiffré), jamais à côté du fichier exporté : celui-ci
    // va souvent sur une clé USB, où une copie effacée reste lisible. Effacé en sortant.
    const QString work = workDir(dir);
    if (QFileInfo(work).isSymLink() || !QDir().mkpath(work)) {
        *error = QCoreApplication::translate("NotebookArchive", "Impossible d'écrire dans %1").arg(work);
        return false;
    }
    QTemporaryFile plain;
    const QString tarFile = reserve(plain, work + QStringLiteral("/export-XXXXXX.tar"), error);
    if (tarFile.isEmpty())
        return false;
    if (!runTar({QStringLiteral("--create"), QStringLiteral("--force-local"), QStringLiteral("--file=") + tarFile,
                 QStringLiteral("--exclude=./") + StateName, QStringLiteral("--directory=") + dir, QStringLiteral(".")},
                QCoreApplication::translate("NotebookArchive", "Copie du cahier…"), parent, error))
        return false;

    const QString part = file + QStringLiteral(".partiel");
    QFile::remove(part);
    const Run r = run(gpg,
                      gpgOptions() + QStringList{QStringLiteral("--symmetric"), QStringLiteral("--cipher-algo"),
                                                 QStringLiteral("AES256"), QStringLiteral("--output"), part, tarFile},
                      passphraseInput(passphrase), QCoreApplication::translate("NotebookArchive", "Chiffrement du cahier…"), parent);
    bool ok = r.ok;
    if (!ok && !r.canceled)
        *error = r.stderrText.isEmpty() ? QCoreApplication::translate("NotebookArchive", "gpg a échoué") : r.stderrText;
    if (ok) {
        QFile archive(part);
        ok = archive.open(QIODevice::ReadWrite);
        if (ok) {
            archive.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
            if (newest.isValid())
                archive.setFileTime(newest, QFileDevice::FileModificationTime);
            ok = ::fsync(archive.handle()) == 0;   // clé USB : écrit pour de bon
            archive.close();
            ok = ok && std::rename(QFile::encodeName(part).constData(), QFile::encodeName(file).constData()) == 0;
        }
        if (!ok)
            *error = QCoreApplication::translate("NotebookArchive", "Impossible d'écrire %1").arg(file);
    }
    if (!ok)
        QFile::remove(part);
    return ok;
}

QString NotebookArchive::extract(const QString &file, const QString &passphrase, const QString &dir, QWidget *parent,
                                 QString *error, Failure *failure, qint64 limit)
{
    error->clear();
    Failure dummy;
    Failure &why = failure ? *failure : dummy;
    why = Failure::Other;
    const QString gpg = gpgProgram();
    if (gpg.isEmpty()) {
        *error = QCoreApplication::translate("NotebookArchive", "gpg n'est pas installé (sudo apt install gnupg)");
        return {};
    }
    // gpg décompresse : quelques Mo peuvent donner des centaines de Go. Plafonné à la place libre.
    if (limit < 0)
        limit = importLimit(dir);
    if (limit <= 0) {
        *error = QCoreApplication::translate("NotebookArchive", "Pas assez de place libre sur le disque du cahier");
        return {};
    }
    QTemporaryFile plain;
    const QString tarFile = reserve(plain, dir + QStringLiteral(".import-XXXXXX.tar"), error);
    if (tarFile.isEmpty())
        return {};
    const Run r = run(gpg,
                      gpgOptions() + QStringList{QStringLiteral("--max-output"), QString::number(limit),
                                                 QStringLiteral("--decrypt"), QStringLiteral("--output"), tarFile, file},
                      passphraseInput(passphrase), QCoreApplication::translate("NotebookArchive", "Déchiffrement…"), parent);
    if (r.canceled) {
        why = Failure::Canceled;
        return {};
    }
    if (!r.ok) {
        if (r.stderrText.contains(QLatin1String("Bad session key"), Qt::CaseInsensitive)) {
            why = Failure::BadPassphrase;
            *error = QCoreApplication::translate("NotebookArchive", "Phrase de passe incorrecte");
        } else if (r.stderrText.contains(QLatin1String("max-output"), Qt::CaseInsensitive)) {
            *error = QCoreApplication::translate("NotebookArchive", "Archive trop grande pour la place libre (plus de %1 une fois déchiffrée)")
                         .arg(QLocale().formattedDataSize(limit));
        } else if (r.stderrText.contains(QLatin1String("no valid OpenPGP data"), Qt::CaseInsensitive)) {
            *error = QCoreApplication::translate("NotebookArchive", "Ce fichier n'est pas un cahier exporté");
        } else {
            *error = r.stderrText.isEmpty() ? QCoreApplication::translate("NotebookArchive", "gpg a échoué") : r.stderrText;
        }
        return {};
    }

    QTemporaryDir stage(dir + QStringLiteral(".import-XXXXXX"));   // 0700
    if (!stage.isValid()) {
        *error = stage.errorString();
        return {};
    }
    // tar refuse déjà les chemins absolus et « .. » ; les liens sont vérifiés ensuite.
    if (!runTar({QStringLiteral("--extract"), QStringLiteral("--force-local"), QStringLiteral("--file=") + tarFile,
                 QStringLiteral("--no-same-owner"), QStringLiteral("--no-overwrite-dir"),
                 QStringLiteral("--directory=") + stage.path()},
                QCoreApplication::translate("NotebookArchive", "Lecture de l'archive…"), parent, error)) {
        why = error->isEmpty() ? Failure::Canceled : Failure::Other;
        if (!error->isEmpty())
            *error = QCoreApplication::translate("NotebookArchive", "Ce fichier n'est pas un cahier exporté (%1)").arg(*error);
        return {};
    }
    // Un cahier ne contient que des fichiers et des dossiers : un lien viendrait d'ailleurs.
    if (!oddEntry(stage.path(), false).isEmpty()) {
        *error = QCoreApplication::translate("NotebookArchive", "Archive refusée : elle contient autre chose que des fichiers et des dossiers");
        return {};
    }
    stage.setAutoRemove(false);
    why = Failure::None;
    return QFileInfo(stage.path()).canonicalFilePath();
}
