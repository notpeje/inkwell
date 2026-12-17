#include "notebook/NoteSaver.h"

#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "project/FileWatcher.h"

#include <QFile>
#include <QTimer>

NoteSaver::NoteSaver(EditorTabs *tabs, const FileWatcher *watcher, QObject *parent)
    : QObject(parent)
    , m_tabs(tabs)
    , m_watcher(watcher)
    , m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    m_timer->setInterval(Delay);
    connect(m_timer, &QTimer::timeout, this, &NoteSaver::save);
    connect(m_tabs, &EditorTabs::editorOpened, this, &NoteSaver::track);
    for (EditorTab *editor : m_tabs->editors())
        track(editor);
}

void NoteSaver::track(EditorTab *editor)
{
    connect(editor, &QsciScintilla::textChanged, m_timer, qOverload<>(&QTimer::start));
}

bool NoteSaver::canSave(const EditorTab *editor) const
{
    if (editor->isUntitled() || editor->diskState() != EditorTab::DiskState::Synced)
        return false;
    // Changement du disque pas encore signalé (FileWatcher regroupe les événements).
    QFile file(editor->filePath());
    if (!file.exists())
        return m_watcher->reference(editor->filePath()).isEmpty();   // note jamais écrite
    return file.open(QIODevice::ReadOnly)
           && FileWatcher::fingerprint(file.readAll()) == m_watcher->reference(editor->filePath());
}

bool NoteSaver::flush()
{
    Q_EMIT flushing();
    return save();
}

bool NoteSaver::save()
{
    m_timer->stop();
    bool clean = true;
    for (EditorTab *editor : m_tabs->editors()) {
        if (!editor->isModified())
            continue;
        if (m_guard && !m_guard())
            return false;
        QString error;
        if (!canSave(editor)) {
            clean = false;
        } else if (!editor->save(&error)) {
            clean = false;
            Q_EMIT failed(tr("%1 non enregistré : %2").arg(editor->displayName(), error));
        }
    }
    return clean;
}
