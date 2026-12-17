#include "app/MemoryTrimmer.h"

#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"

#include <QTimer>

#include <cstdlib>   // définit __GLIBC__
#ifdef __GLIBC__
#include <malloc.h>
#endif

MemoryTrimmer::MemoryTrimmer(QObject *parent)
    : QObject(parent)
    , m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    m_timer->setInterval(Delay);
    connect(m_timer, &QTimer::timeout, this, &MemoryTrimmer::trim);
}

void MemoryTrimmer::watch(EditorTabs *tabs)
{
    connect(tabs, &EditorTabs::editorOpened, this, [this](EditorTab *editor) {
        connect(editor, &QObject::destroyed, this, &MemoryTrimmer::schedule);
    });
    connect(tabs, &QObject::destroyed, this, &MemoryTrimmer::schedule);
}

void MemoryTrimmer::schedule()
{
    m_timer->start();   // repoussé à chaque fermeture
}

void MemoryTrimmer::trim()
{
#ifdef __GLIBC__
    malloc_trim(0);
#endif
    Q_EMIT trimmed();
}
