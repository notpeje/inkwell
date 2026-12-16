#include "git/GitGutter.h"

#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"
#include "git/GitRepository.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QTimer>

GitGutter::GitGutter(EditorTabs *tabs, QObject *parent)
    : QObject(parent)
    , m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    m_timer->setInterval(250);
    connect(m_timer, &QTimer::timeout, this, &GitGutter::compare);
    connect(&m_command, &GitCommand::finished, this, &GitGutter::onBlob);
    connect(tabs, &EditorTabs::currentEditorChanged, this, &GitGutter::onCurrentChanged);
}

void GitGutter::setRepository(GitRepository *repository)
{
    m_repository = repository;
    connect(repository, &GitRepository::changed, this, &GitGutter::reload);
    connect(repository, &GitRepository::refreshed, this, &GitGutter::reload);
    reload();
}

void GitGutter::onCurrentChanged(EditorTab *editor)
{
    if (editor != m_editor) {
        if (m_editor)
            disconnect(m_editor, nullptr, m_timer, nullptr);
        m_editor = editor;
        if (editor)
            connect(editor, &QsciScintilla::textChanged, m_timer, qOverload<>(&QTimer::start));
    }
    reload();   // aussi après « enregistrer sous » ou un renommage
}

void GitGutter::reload()
{
    QString key;
    QString relative;
    if (m_editor && m_repository && m_repository->isRepository() && !m_editor->isUntitled()) {
        relative = QDir(m_repository->topLevel()).relativeFilePath(m_editor->filePath());
        if (relative.startsWith(QLatin1String("../")) || QDir::isAbsolutePath(relative))
            relative.clear();
    }
    if (!relative.isEmpty()) {
        // L'index est remplacé à chaque changement : date et taille suffisent à le voir.
        const QFileInfo index(m_repository->gitDir() + QStringLiteral("/index"));
        key = QStringLiteral("%1\n%2\n%3").arg(m_editor->filePath()).arg(index.lastModified().toMSecsSinceEpoch()).arg(index.size());
    }
    if (key == m_key)
        return;
    m_command.stop();
    const bool sameFile = key.section(QLatin1Char('\n'), 0, 0) == m_key.section(QLatin1Char('\n'), 0, 0);
    m_key = key;
    // Même fichier : les marques restent le temps de la lecture.
    if (!sameFile || key.isEmpty()) {
        m_hasBase = false;
        m_base.clear();
        compare();
    }
    if (!key.isEmpty())
        m_command.start(m_repository->topLevel(),
                        {QStringLiteral("cat-file"), QStringLiteral("blob"), QStringLiteral(":0:") + relative}, MaxTextSize);
}

void GitGutter::onBlob(const GitCommand::Result &result)
{
    const TextEncoding::Decoded base = TextEncoding::decode(result.output);
    m_hasBase = result.ok() && !result.truncated && !base.invalid;
    m_base = m_hasBase ? LineDiff::split(base.text) : QStringList();
    compare();
}

void GitGutter::compare()
{
    m_timer->stop();
    if (!m_editor)
        return;
    const bool comparable = m_hasBase && !m_editor->hasInvalidUtf8() && m_editor->length() <= MaxTextSize;
    m_editor->setChanges(comparable ? LineDiff::compute(m_base, LineDiff::split(m_editor->text())) : QList<LineDiff::Hunk>());
}

bool GitGutter::goToChange(int step)
{
    compare();
    if (!m_editor || m_editor->changes().isEmpty())
        return false;
    int line = 0;
    int column = 0;
    m_editor->getCursorPosition(&line, &column);
    const QList<LineDiff::Hunk> &hunks = m_editor->changes();
    const LineDiff::Hunk *target = nullptr;
    for (const LineDiff::Hunk &h : hunks) {
        const int start = std::min(h.newStart, m_editor->lines() - 1);
        if (step > 0 && start > line) {
            target = &h;
            break;
        }
        if (step < 0 && start < line)
            target = &h;
    }
    if (!target)
        target = step > 0 ? &hunks.constFirst() : &hunks.constLast();
    m_editor->goTo(target->newStart);
    return true;
}

bool GitGutter::revertHunk()
{
    compare();
    if (!m_editor)
        return false;
    int line = 0;
    int column = 0;
    m_editor->getCursorPosition(&line, &column);
    for (const LineDiff::Hunk &h : m_editor->changes()) {
        // Suppression : la marque est sur la ligne qui précède, le curseur arrive sur la suivante.
        const bool here = h.newCount > 0 ? line >= h.newStart && line < h.newStart + h.newCount
                                         : line == h.newStart || line == h.newStart - 1;
        if (!here)
            continue;
        m_editor->replaceLines(h.newStart, h.newCount, m_base.mid(h.oldStart, h.oldCount));
        compare();
        return true;
    }
    return false;
}
