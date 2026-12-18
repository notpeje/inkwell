#include "notebook/NotebookTransfer.h"

#include "notebook/NotebookArchive.h"

#include <QDir>
#include <QFileInfo>
#include <QLocale>

namespace {

QString shown(const QDateTime &date)
{
    return date.isValid() ? QLocale().toString(date, QLocale::ShortFormat) : NotebookTransfer::tr("aucune note");
}

} // namespace

NotebookTransfer::NotebookTransfer(QWidget *window, QObject *parent)
    : QObject(parent)
    , m_window(window)
    , m_prompts(ArchivePrompts::dialogs(window))
{
}

bool NotebookTransfer::exportTo(const QString &dir, const QString &file)
{
    const QString title = tr("Exporter le cahier");
    if (!NotebookArchive::isAvailable()) {
        Q_EMIT errorOccurred(title, tr("gpg n'est pas installé (sudo apt install gnupg)"));
        return false;
    }
    const QDateTime newest = NotebookArchive::newestNote(dir);
    const QFileInfo existing(file);
    // 2 s : précision des dates sur une clé USB en FAT.
    if (existing.exists() && newest.isValid() && existing.lastModified() > newest.addSecs(2)
        && !m_prompts.confirm(tr("Ce fichier semble plus récent que le cahier.\n\nFichier : %1\nCahier : %2\n\nLe remplacer ?")
                                  .arg(shown(existing.lastModified()), shown(newest)),
                              tr("Remplacer")))
        return false;
    const std::optional<QString> passphrase =
        m_prompts.newPassphrase(tr("Phrase de passe du fichier exporté. Elle n'est gardée nulle part : sans elle, "
                                   "le fichier ne peut plus être ouvert."));
    if (!passphrase)
        return false;
    QString error;
    if (NotebookArchive::write(dir, file, *passphrase, newest, m_window, &error)) {
        Q_EMIT message(tr("Cahier exporté dans %1").arg(file));
        return true;
    }
    if (!error.isEmpty())
        Q_EMIT errorOccurred(title, error);
    return false;
}

bool NotebookTransfer::importFrom(const QString &file, const QString &dir, const QDateTime &newest)
{
    const QString title = tr("Importer un cahier");
    if (!NotebookArchive::isAvailable()) {
        Q_EMIT errorOccurred(title, tr("gpg n'est pas installé (sudo apt install gnupg)"));
        return false;
    }
    QDir().mkpath(QFileInfo(dir).absolutePath());
    // Déchiffré avant de remplacer quoi que ce soit : archive entière, phrase de passe connue.
    QString stage, error;
    for (QString retry;;) {
        const std::optional<QString> passphrase = m_prompts.passphrase(tr("Phrase de passe de %1").arg(file), retry);
        if (!passphrase)
            return false;
        NotebookArchive::Failure failure = NotebookArchive::Failure::None;
        stage = NotebookArchive::extract(file, *passphrase, dir, m_window, &error, &failure);
        if (!stage.isEmpty())
            break;
        if (failure != NotebookArchive::Failure::BadPassphrase) {
            if (!error.isEmpty())
                Q_EMIT errorOccurred(title, error);
            return false;
        }
        retry = error;
    }

    const QDateTime date = NotebookArchive::newestNote(stage);
    const bool replaces = QFileInfo::exists(dir) && !QDir(dir).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
    const bool older = newest.isValid() && (!date.isValid() || newest > date.addSecs(2));
    bool ok = true;
    error.clear();
    if (replaces) {
        ok = m_prompts.confirm((older ? tr("Attention : le cahier actuel est plus récent que ce fichier.\n\n") : QString())
                                   + tr("Dernière note du fichier : %1\nDernière note du cahier actuel : %2\n\n"
                                        "Remplacer le cahier ? L'actuel sera gardé à côté, dans un autre dossier.")
                                         .arg(shown(date), shown(newest)),
                               tr("Remplacer"));
        const QString kept =
            dir + QStringLiteral(".ancien-") + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
        if (ok) {
            if (QDir().rename(dir, kept))
                Q_EMIT message(tr("Ancien cahier gardé dans %1").arg(kept));
            else
                ok = false, error = tr("Impossible de déplacer %1").arg(dir);
        }
        if (ok && !QDir().rename(stage, dir)) {
            QDir().rename(kept, dir);
            ok = false, error = tr("Impossible d'écrire %1").arg(dir);
        }
    } else {
        QDir().rmdir(dir);   // vide, ou absent
        if (!QDir().rename(stage, dir))
            ok = false, error = tr("Impossible d'écrire %1").arg(dir);
    }
    if (!ok) {
        QDir(stage).removeRecursively();   // notre copie, pas l'archive
        if (!error.isEmpty())
            Q_EMIT errorOccurred(title, error);
    }
    return ok;
}
