#include "app/FileSyncController.h"

#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"
#include "project/FileWatcher.h"
#include "ui/DiskChangeBar.h"

#include <algorithm>

FileSyncController::FileSyncController(EditorColumns *columns, DiskChangeBar *bar, QObject *parent)
    : QObject(parent)
    , m_columns(columns)
    , m_bar(bar)
    , m_watcher(new FileWatcher(this))
{
    connect(m_columns, &EditorColumns::editorOpened, this, &FileSyncController::track);
    connect(m_columns, &EditorColumns::currentEditorChanged, m_bar, &DiskChangeBar::setEditor);
    connect(m_watcher, &FileWatcher::fileChanged, this, &FileSyncController::onFileChanged);
    connect(m_watcher, &FileWatcher::fileRemoved, this, &FileSyncController::onFileRemoved);
    connect(m_watcher, &FileWatcher::fileRestored, this, &FileSyncController::onFileRestored);

    connect(m_bar, &DiskChangeBar::reloadRequested, this, &FileSyncController::reload);
    connect(m_bar, &DiskChangeBar::keepRequested, this, &FileSyncController::keepMine);
    connect(m_bar, &DiskChangeBar::saveRequested, m_columns, [this](EditorTab *e) { m_columns->save(e); });
    connect(m_bar, &DiskChangeBar::closeRequested, m_columns,
            [this](EditorTab *e) { m_columns->close(e); });

    for (EditorTab *e : m_columns->editors())
        track(e);
}

void FileSyncController::track(EditorTab *editor)
{
    if (m_paths.contains(editor))
        return;
    m_paths.insert(editor, QString());
    follow(editor, editor->filePath());
    connect(editor, &EditorTab::filePathChanged, this, [this, editor](const QString &path) { follow(editor, path); });
    connect(editor, &EditorTab::saved, this, [this, editor](const QString &path) { follow(editor, path); });
    connect(editor, &QObject::destroyed, this, [this](QObject *obj) {
        leave(m_paths.take(obj));
    });
}

void FileSyncController::follow(EditorTab *editor, const QString &path)
{
    const QString old = m_paths.value(editor);
    m_paths.insert(editor, path);
    if (old != path)
        leave(old);
    if (!path.isEmpty())
        m_watcher->watch(path);   // nouvelle référence : le contenu qu'on vient d'écrire
}

void FileSyncController::leave(const QString &path)
{
    // Fichier fermé puis rouvert : l'ancien onglet est détruit après l'arrivée du nouveau, qui
    // a encore besoin de la surveillance.
    const bool used = std::any_of(m_paths.cbegin(), m_paths.cend(), [&path](const QString &p) { return p == path; });
    if (!path.isEmpty() && !used)
        m_watcher->unwatch(path);
}

void FileSyncController::reload(EditorTab *editor)
{
    if (!editor)
        return;
    QString error;
    if (!editor->reload(&error)) {
        Q_EMIT errorOccurred(tr("Rechargement impossible"),
                             tr("Impossible de relire %1 :\n%2").arg(editor->filePath(), error));
        return;
    }
    m_watcher->watch(editor->filePath());
}

void FileSyncController::keepMine(EditorTab *editor)
{
    if (editor)
        editor->setDiskState(EditorTab::DiskState::Synced);
}

void FileSyncController::onFileChanged(const QString &path)
{
    Q_EMIT diskChanged();
    EditorTab *editor = m_columns->findEditor(path);
    if (!editor)
        return;
    if (!editor->isModified()) {
        reload(editor);
        Q_EMIT message(tr("%1 rechargé : modifié sur le disque").arg(editor->displayName()));
        return;
    }
    // Le disque a peut-être reçu exactement le texte de l'éditeur (autre programme,
    // copie…) : plus rien à enregistrer.
    const std::optional<QByteArray> mine = editor->encodedText();
    if (mine && FileWatcher::fingerprint(*mine) == m_watcher->reference(path)) {
        editor->setModified(false);
        editor->setDiskState(EditorTab::DiskState::Synced);
        return;
    }
    editor->setDiskState(EditorTab::DiskState::Changed);
}

void FileSyncController::onFileRemoved(const QString &path)
{
    Q_EMIT diskChanged();
    if (EditorTab *editor = m_columns->findEditor(path))
        editor->setDiskState(EditorTab::DiskState::Removed);
}

void FileSyncController::onFileRestored(const QString &path)
{
    Q_EMIT diskChanged();
    EditorTab *editor = m_columns->findEditor(path);
    if (editor && editor->diskState() == EditorTab::DiskState::Removed)
        editor->setDiskState(EditorTab::DiskState::Synced);
}
