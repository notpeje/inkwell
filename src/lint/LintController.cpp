#include "lint/LintController.h"

#include "editor/EditorTab.h"
#include "editor/EditorTabs.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QTimer>

#include <utility>

#include <sys/resource.h>

namespace {

QString firstLine(const EditorTab *editor)
{
    return editor->text(0).trimmed();
}

std::optional<LintTool::Id> toolFor(const EditorTab *editor)
{
    if (!editor || editor->hasInvalidUtf8())
        return std::nullopt;
    return LintTool::forText(editor->language(), editor->filePath(), firstLine(editor));
}

} // namespace

LintController::LintController(EditorTabs *tabs, QObject *parent)
    : QObject(parent)
    , m_tabs(tabs)
    , m_timer(new QTimer(this))
    , m_timeout(new QTimer(this))
{
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &LintController::run);
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(Timeout);
    connect(m_timeout, &QTimer::timeout, this, [this] {
        stop();
        m_error = tr("Analyse trop longue, abandonnée");
        Q_EMIT updated();
    });
    connect(tabs, &EditorTabs::editorOpened, this, &LintController::track);
    connect(tabs, &EditorTabs::currentEditorChanged, this, &LintController::onCurrentChanged);
}

LintController::~LintController()
{
    for (QProcess *process : findChildren<QProcess *>(Qt::FindDirectChildrenOnly)) {
        process->disconnect(this);
        if (process->state() != QProcess::NotRunning) {
            process->kill();
            process->waitForFinished(1000);
        }
    }
}

void LintController::setEnabled(bool enabled)
{
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    stop();
    m_timer->stop();
    m_error.clear();
    for (EditorTab *e : m_tabs->editors()) {
        e->setProblems({});
        m_stale.insert(e);
    }
    if (enabled)
        schedule(m_current, 0);
    Q_EMIT updated();
}

QString LintController::toolName() const
{
    const std::optional<LintTool::Id> tool = m_enabled ? toolFor(m_current) : std::nullopt;
    return tool && !LintTool::executable(*tool).isEmpty() ? LintTool::program(*tool) : QString();
}

void LintController::track(EditorTab *editor)
{
    m_stale.insert(editor);
    connect(editor, &QsciScintilla::textChanged, this, [this, editor] { schedule(editor, TypingDelay); });
    connect(editor, &EditorTab::languageChanged, this, [this, editor] { schedule(editor, 0); });
    connect(editor, &EditorTab::saved, this, [this, editor] { schedule(editor, 0); });
    connect(editor, &QObject::destroyed, this, [this](QObject *obj) { m_stale.remove(obj); });
    // Le premier onglet devient courant avant d'être annoncé (editorOpened).
    schedule(editor, 0);
}

void LintController::onCurrentChanged(EditorTab *editor)
{
    // Aussi émis quand le nom ou l'état modifié change : rien à refaire alors.
    if (editor == m_current)
        return;
    stop();
    m_timer->stop();
    m_current = editor;
    m_error.clear();
    if (editor && m_stale.contains(editor))
        schedule(editor, 0);
    Q_EMIT updated();
}

void LintController::schedule(EditorTab *editor, int delay)
{
    if (!editor)
        return;
    m_stale.insert(editor);
    if (m_enabled && editor == m_current)
        m_timer->start(delay);
}

void LintController::stop()
{
    m_timeout->stop();
    if (QProcess *process = std::exchange(m_process, nullptr)) {
        process->disconnect(this);
        connect(process, &QProcess::finished, process, &QObject::deleteLater);
        if (process->state() == QProcess::NotRunning)
            process->deleteLater();
        else
            process->kill();
    }
}

void LintController::run()
{
    stop();
    EditorTab *editor = m_current;
    if (!editor || !m_enabled)
        return;
    m_stale.remove(editor);
    const std::optional<LintTool::Id> tool = toolFor(editor);
    const QString program = tool ? LintTool::executable(*tool) : QString();
    if (program.isEmpty() || editor->length() > MaxTextSize) {
        editor->setProblems({});
        m_error.clear();
        Q_EMIT updated();
        return;
    }
    const QString path = editor->filePath();
    const QString dir = path.isEmpty() ? QString() : QFileInfo(path).absolutePath();
    auto *process = new QProcess(this);
    m_process = process;
    process->setWorkingDirectory(!dir.isEmpty() && QDir(dir).exists() ? dir : QDir::rootPath());
    process->setChildProcessModifier([] {
        const rlimit memory{MaxMemory, MaxMemory};
        const rlimit cpu{Timeout / 1000, Timeout / 1000};
        const rlimit core{0, 0};
        setrlimit(RLIMIT_AS, &memory);
        setrlimit(RLIMIT_CPU, &cpu);
        setrlimit(RLIMIT_CORE, &core);
    });
    const LintTool::Id id = *tool;
    auto end = [this, process, editor = QPointer<EditorTab>(editor), id] {
        if (process == m_process)
            onFinished(process, editor, id);
    };
    connect(process, &QProcess::finished, this, end);
    connect(process, &QProcess::errorOccurred, this, [end](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            end();
    });
    m_timeout->start();
    process->start(program, LintTool::arguments(id, path, firstLine(editor)));
    process->write(editor->text().toUtf8());
    process->closeWriteChannel();
}

void LintController::onFinished(QProcess *process, EditorTab *editor, LintTool::Id tool)
{
    m_timeout->stop();
    m_process = nullptr;
    process->deleteLater();
    // Texte changé entre-temps : une nouvelle analyse est déjà prévue.
    if (!editor || m_stale.contains(editor))
        return;
    const std::optional<QList<LintProblem>> problems =
        process->error() == QProcess::FailedToStart ? std::nullopt : LintTool::parse(tool, process->readAllStandardOutput());
    // Échec (configuration illisible…) : les anciens repères ne valent plus rien.
    editor->setProblems(problems.value_or(QList<LintProblem>()));
    m_error.clear();
    if (!problems) {
        m_error = QString::fromUtf8(process->readAllStandardError()).trimmed().left(500);
        if (m_error.isEmpty())
            m_error = tr("%1 n'a pas donné de résultat").arg(LintTool::program(tool));
    }
    Q_EMIT updated();
}
