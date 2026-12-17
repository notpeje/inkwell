#include "notebook/NotebookLocator.h"

#include "config/Config.h"
#include "notebook/Vault.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("NotebookLocator", text);
}

// Chemin réel s'il existe (liens suivis), sinon chemin absolu nettoyé.
QString realPath(const QString &path)
{
    const QString canonical = QFileInfo(path).canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(QDir(path).absolutePath()) : canonical;
}

} // namespace

NotebookLocator::NotebookLocator(Config *config, QWidget *window)
    : m_config(config)
{
    m_askFolder = [this, window]() -> QString {
        // Première bascule : expliquer, et proposer un dossier tout prêt.
        const QString proposed = QDir::home().filePath(QStringLiteral("cahier"));
        QMessageBox box(QMessageBox::Question, tr("Premier cahier"),
                        tr("Où ranger les notes du cahier ?\n\nLa question n'est posée qu'une fois."),
                        QMessageBox::Cancel, window);
        box.setTextFormat(Qt::PlainText);
        QPushButton *use = box.addButton(tr("Utiliser ~/cahier"), QMessageBox::AcceptRole);
        QPushButton *other = box.addButton(tr("Autre dossier…"), QMessageBox::ActionRole);
        box.setDefaultButton(use);
        auto *encrypt = new QCheckBox(tr("Protéger par un mot de passe (notes chiffrées)"), &box);
        const bool available = Vault::isAvailable();
        encrypt->setChecked(available);
        encrypt->setEnabled(available);
        if (!available)
            encrypt->setText(tr("Protéger par un mot de passe : installer d'abord gocryptfs\n(sudo apt install gocryptfs)"));
        box.setCheckBox(encrypt);
        box.exec();
        m_encrypt = encrypt->isChecked();
        if (box.clickedButton() == use)
            return proposed;
        if (box.clickedButton() != other)
            return {};
        return QFileDialog::getExistingDirectory(window, tr("Dossier du cahier"), QDir::homePath());
    };
    m_confirm = [window](const QString &question) {
        QMessageBox box(QMessageBox::Question, tr("Cahier"), question, QMessageBox::Yes | QMessageBox::Cancel, window);
        box.setTextFormat(Qt::PlainText);
        box.setDefaultButton(QMessageBox::Yes);
        return box.exec() == QMessageBox::Yes;
    };
}

QString NotebookLocator::configured() const
{
    QString path = m_config->notebook().path;
    if (path == QLatin1String("~") || path.startsWith(QLatin1String("~/")))
        path.replace(0, 1, QDir::homePath());
    return path.isEmpty() ? path : QDir::cleanPath(path);
}

QString NotebookLocator::folderError(const QString &dir)
{
    if (!QDir::isAbsolutePath(dir))
        return tr("notebook.path doit commencer par « / » ou « ~/ »");
    // Tout y serait parcouru, et enregistré sans demander.
    const QString real = realPath(dir);
    if (real == QLatin1String("/") || real == realPath(QDir::homePath()))
        return tr("le cahier doit avoir son propre dossier, pas %1").arg(real);
    if (QFileInfo::exists(dir) && !QFileInfo(dir).isDir())
        return tr("%1 n'est pas un dossier").arg(dir);
    return {};
}

QString NotebookLocator::ensure(QString *error)
{
    error->clear();
    QString dir = configured();
    const bool ask = dir.isEmpty();
    if (ask) {
        dir = m_askFolder();
        if (dir.isEmpty())
            return {};
    }
    *error = folderError(dir);
    if (!error->isEmpty())
        return {};
    if (!QFileInfo::exists(dir)) {
        // Choisi à l'instant : créé sans redemander.
        if (!ask && !m_confirm(tr("Le dossier du cahier n'existe pas :\n%1\n\nLe créer ?").arg(dir)))
            return {};
        if (!QDir().mkpath(dir)) {
            *error = tr("impossible de créer %1").arg(dir);
            return {};
        }
    }
    if (ask && m_encrypt && m_prepare && !Vault::isVault(dir) && !m_prepare(dir, error)) {
        QDir().rmdir(dir);   // seulement s'il est vide
        return {};
    }
    if (ask && !m_config->writeNotebookPath(dir, error))
        return {};
    return realPath(dir);
}

bool NotebookLocator::contains(const QString &path) const
{
    const QString dir = configured();
    if (dir.isEmpty() || path.isEmpty() || !folderError(dir).isEmpty())
        return false;
    const QString root = realPath(dir), real = realPath(path);
    return real == root || real.startsWith(root + QLatin1Char('/'));
}
