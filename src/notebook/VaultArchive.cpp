#include "notebook/VaultArchive.h"

#include "notebook/Vault.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProgressDialog>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <cstdio>
#include <unistd.h>

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("VaultArchive", text);
}

bool runTar(const QStringList &arguments, const QString &label, QWidget *parent, QString *error)
{
    const QString tar = QStandardPaths::findExecutable(QStringLiteral("tar"));
    if (tar.isEmpty()) {
        *error = tr("tar n'est pas installé");
        return false;
    }
    QProcess process;
    process.setWorkingDirectory(QDir::rootPath());
    QProgressDialog progress(label, tr("Annuler"), 0, 0, parent);
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setMinimumDuration(400);
    progress.setValue(0);
    QEventLoop loop;
    bool canceled = false;
    QObject::connect(&process, &QProcess::finished, &loop, &QEventLoop::quit);
    QObject::connect(&process, &QProcess::errorOccurred, &loop, [&loop](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            loop.quit();
    });
    QObject::connect(&progress, &QProgressDialog::canceled, &process, [&] {
        canceled = true;
        process.kill();
    });
    process.start(tar, arguments, QIODevice::ReadOnly);
    if (process.state() != QProcess::NotRunning)
        loop.exec();
    if (canceled) {
        error->clear();   // voulu : rien à dire
        return false;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0 || process.error() == QProcess::FailedToStart) {
        *error = QString::fromLocal8Bit(process.readAllStandardError()).trimmed().left(500);
        if (error->isEmpty())
            *error = tr("tar a échoué");
        return false;
    }
    return true;
}

} // namespace

bool VaultArchive::write(const QString &dir, const QString &file, const QDateTime &newest, QWidget *parent, QString *error)
{
    const QString folder = QFileInfo(QFileInfo(file).absolutePath()).canonicalFilePath();
    if (folder == dir || folder.startsWith(dir + QLatin1Char('/'))) {
        *error = tr("L'archive ne peut pas être dans le coffre lui-même");
        return false;
    }
    const QString part = file + QStringLiteral(".partiel");
    const bool made = runTar({QStringLiteral("--create"), QStringLiteral("--force-local"), QStringLiteral("--file=") + part,
                              QStringLiteral("--exclude=./gocryptfs.conf.bak"), QStringLiteral("--directory=") + dir,
                              QStringLiteral(".")},
                             tr("Copie du coffre…"), parent, error);
    QFile archive(part);
    bool ok = made && archive.open(QIODevice::ReadWrite);
    if (ok) {
        archive.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        if (newest.isValid())
            archive.setFileTime(newest, QFileDevice::FileModificationTime);
        ok = ::fsync(archive.handle()) == 0;   // clé USB : écrit pour de bon
        archive.close();
        ok = ok && std::rename(QFile::encodeName(part).constData(), QFile::encodeName(file).constData()) == 0;
        if (!ok)
            *error = tr("Impossible d'écrire %1").arg(file);
    } else if (made) {
        *error = archive.errorString();
    }
    if (!ok)
        QFile::remove(part);
    return ok;
}

QString VaultArchive::extract(const QString &file, const QString &dir, QWidget *parent, QString *error)
{
    QTemporaryDir stage(dir + QStringLiteral(".import-XXXXXX"));   // 0700
    if (!stage.isValid()) {
        *error = stage.errorString();
        return {};
    }
    if (!runTar({QStringLiteral("--extract"), QStringLiteral("--force-local"), QStringLiteral("--file=") + file,
                 QStringLiteral("--no-same-owner"), QStringLiteral("--no-overwrite-dir"),
                 QStringLiteral("--directory=") + stage.path()},
                tr("Lecture de l'archive…"), parent, error))
        return {};
    // Un coffre ne contient que des fichiers et des dossiers : un lien viendrait d'ailleurs.
    for (QDirIterator it(stage.path(), QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                         QDirIterator::Subdirectories); it.hasNext();) {
        const QFileInfo info = it.nextFileInfo();
        if (info.isSymLink() || (!info.isFile() && !info.isDir())) {
            *error = tr("Archive refusée : elle contient autre chose que des fichiers et des dossiers");
            return {};
        }
    }
    if (!Vault::isVault(stage.path())) {
        *error = tr("Ce fichier n'est pas un coffre du cahier");
        return {};
    }
    stage.setAutoRemove(false);
    return QFileInfo(stage.path()).canonicalFilePath();
}
