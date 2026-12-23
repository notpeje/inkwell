#include "notebook/NotebookHost.h"

#include "config/Config.h"
#include "notebook/NotebookArchive.h"
#include "notebook/NotebookLocator.h"
#include "notebook/NotebookSpace.h"
#include "notebook/NotebookTransfer.h"

#include <QApplication>
#include <QDate>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QStackedWidget>

NotebookHost::NotebookHost(Config *config, QMenu *menu, QStackedWidget *spaces, QWidget *window)
    : QObject(window)
    , m_config(config)
    , m_menu(menu)
    , m_spaces(spaces)
    , m_locator(std::make_unique<NotebookLocator>(config, window))
    , m_claim(new NotebookClaim(this))
    , m_transfer(new NotebookTransfer(window, this))
{
    m_claim->setYielder([this] { return yield(); });
    connect(m_claim, &NotebookClaim::granted, this, &NotebookHost::create);
    connect(m_claim, &NotebookClaim::refused, this, &NotebookHost::refused);
    connect(m_transfer, &NotebookTransfer::message, this,
            [this](const QString &text) { Q_EMIT message(text, MessageTime::Long); });
    connect(m_transfer, &NotebookTransfer::errorOccurred, this, &NotebookHost::errorOccurred);
}

NotebookHost::~NotebookHost()
{
    destroySpace();   // avant le verrou, dont ses écritures dépendent
}

void NotebookHost::destroySpace()
{
    // Mis à zéro d'abord : la destruction des onglets émet encore des signaux.
    NotebookSpace *space = m_space;
    m_space.clear();
    delete space;
}

NotebookSpace *NotebookHost::space() const
{
    return m_space;
}

bool NotebookHost::isShown() const
{
    return m_space && m_spaces->currentWidget() == m_space;
}

bool NotebookHost::isPending() const
{
    return m_claim->isPending();
}

bool NotebookHost::checkHeld()
{
    if (!m_space || m_claim->isHeld())
        return true;
    lose();
    return false;
}

void NotebookHost::release()
{
    m_claim->release();
}

void NotebookHost::open()
{
    QString error;
    const bool unset = m_config->notebook().path.isEmpty();
    const QString dir = m_locator->ensure(&error);
    if (unset && !dir.isEmpty())
        Q_EMIT configWritten();
    if (dir.isEmpty()) {
        if (!error.isEmpty())
            Q_EMIT message(tr("Cahier : %1").arg(error), MessageTime::Long);
        return;
    }
    checkHeld();
    if (m_space && m_dir == dir) {
        m_space->saveAll();
        Q_EMIT showRequested();
        return;
    }
    if (m_space) {   // autre dossier dans config.json depuis la dernière fois
        if (!m_space->prepareClose())
            return;
        drop();
    }
    m_dir = dir;
    if (m_claim->acquire(lockDir()))
        create();
}

QString NotebookHost::lockDir() const
{
    return NotebookSpace::stateDir(m_dir);
}

bool NotebookHost::canWrite()
{
    if (!m_claim->isHeld()) {
        // Pas tout de suite : appelé depuis le cahier, qui va être détruit.
        QMetaObject::invokeMethod(this, &NotebookHost::lose, Qt::QueuedConnection);
        return false;
    }
    return true;
}

void NotebookHost::create()
{
    if (const QString intruder = NotebookSpace::intruderInState(m_dir); !intruder.isEmpty()) {
        m_claim->release();
        Q_EMIT message(tr("Cahier refusé : %1 n'est pas un fichier ordinaire").arg(intruder), MessageTime::Long);
        return;
    }
    m_space = new NotebookSpace(m_dir, m_menu, m_spaces);
    m_spaces->addWidget(m_space);
    m_space->setGuard([this] { return canWrite(); });
    Q_EMIT created(m_space);
    m_space->restore();
    Q_EMIT showRequested();
}

void NotebookHost::drop()
{
    Q_EMIT closing(m_space);
    destroySpace();
}

bool NotebookHost::yield()
{
    if (m_busy)   // question ouverte, ou copie en cours
        return false;
    if (!m_space)
        return true;
    if (!m_claim->isHeld()) {
        lose();
        return true;
    }
    // Un dialogue ou un menu du cahier est peut-être ouvert, ou une note en conflit.
    if (QApplication::activeModalWidget() || QApplication::activePopupWidget() || !m_space->saveAll()
        || !m_space->prepareClose())
        return false;
    drop();
    Q_EMIT message(tr("Cahier passé dans une autre fenêtre"), MessageTime::Normal);
    return true;
}

void NotebookHost::lose()
{
    // Dialogue ouvert depuis le cahier : le garder en vie, la prochaine écriture rappellera.
    if (!m_space || QApplication::activeModalWidget())
        return;
    m_space->abandon();
    drop();
    m_claim->release();
    Q_EMIT message(tr("Cahier repris par une autre fenêtre ; le texte non enregistré y sera proposé à la prochaine ouverture"),
                   MessageTime::Long);
}

void NotebookHost::exportNotebook()
{
    if (!m_space)
        return;
    if (!m_space->saveAll())
        return;
    const QString name = QStringLiteral("cahier-%1.tar.gpg").arg(QDate::currentDate().toString(Qt::ISODate));
    // La question « remplacer ? » compare aussi les dates : posée par NotebookTransfer.
    const QString file = QFileDialog::getSaveFileName(m_spaces->window(), tr("Exporter le cahier"),
                                                      QDir::home().filePath(name), tr("Cahier exporté (*.tar.gpg)"));
    if (!file.isEmpty())
        m_transfer->exportTo(m_dir, file);
}

void NotebookHost::importNotebook()
{
    const QString file = QFileDialog::getOpenFileName(m_spaces->window(), tr("Importer un cahier exporté"),
                                                      QDir::homePath(), tr("Cahier exporté (*.tar.gpg *.gpg)"));
    if (!file.isEmpty())
        importNotebook(file);
}

void NotebookHost::importNotebook(const QString &file)
{
    QString dir = m_locator->configured();
    const bool unset = dir.isEmpty();
    if (unset) {
        dir = QDir::home().filePath(QStringLiteral("cahier"));
        if (QFileInfo::exists(dir) && !QDir(dir).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot))
            dir += QStringLiteral("-importe");
    } else if (const QString error = NotebookLocator::folderError(dir); !error.isEmpty()) {
        Q_EMIT message(tr("Cahier : %1").arg(error), MessageTime::Long);
        return;
    }
    if (const QString real = QFileInfo(dir).canonicalFilePath(); !real.isEmpty())
        dir = real;

    // Personne ne doit écrire dans le cahier remplacé : fermé ici, et pris aux autres fenêtres.
    QDateTime newest;
    const bool shown = isShown();
    if (m_space) {
        if (!m_space->saveAll() || !m_space->prepareClose())
            return;
        newest = NotebookArchive::newestNote(m_space->dir());
        drop();
    } else if (QFileInfo::exists(dir)) {
        m_dir = dir;
        if (!m_claim->acquire(lockDir())) {
            m_claim->release();
            Q_EMIT message(tr("Cahier ouvert dans une autre fenêtre : l'y fermer d'abord"), MessageTime::Long);
            return;
        }
        newest = NotebookArchive::newestNote(dir);
    }
    m_busy = true;
    const bool imported = m_transfer->importFrom(file, dir, newest);
    m_busy = false;
    m_claim->release();
    if (!imported) {
        if (shown)
            open();   // rien n'a changé : le cahier revient
        return;
    }
    QString error;
    if (unset && !m_config->writeNotebookPath(dir, &error)) {
        Q_EMIT errorOccurred(tr("Importer un cahier"), error);
        return;
    }
    if (unset)
        Q_EMIT configWritten();
    open();
}

void NotebookHost::refused(NotebookClaim::Refusal reason)
{
    switch (reason) {
    case NotebookClaim::Refusal::Kept:
        Q_EMIT message(tr("L'autre fenêtre garde le cahier : une question ou une note en conflit y attend une réponse"),
                       MessageTime::Long);
        break;
    case NotebookClaim::Refusal::Error:
        Q_EMIT message(tr("Cahier : impossible d'écrire dans %1").arg(lockDir()), MessageTime::Long);
        break;
    case NotebookClaim::Refusal::NoAnswer:
        if (m_locator->confirm(tr("La fenêtre qui tient le cahier ne répond pas.\n\nReprendre le cahier ici ? "
                                  "Elle ne pourra plus y écrire ; ce qu'elle n'a pas enregistré restera dans "
                                  "les copies de secours."))
            && m_claim->force(lockDir()))
            create();
        break;
    }
}
