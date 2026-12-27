#include "opencode/AgentTerminals.h"

#include "opencode/AgentRuns.h"
#include "terminal/TerminalPanel.h"
#include "ui/RoundedPanel.h"

#include <QLabel>

AgentTerminals::AgentTerminals(AgentRuns *runs, QWidget *parent)
    : QStackedWidget(parent)
    , m_runs(runs)
    , m_idle(new QLabel(this))
{
    m_idle->setTextFormat(Qt::PlainText);
    m_idle->setAlignment(Qt::AlignCenter);
    m_idle->setWordWrap(true);
    addWidget(m_idle);
    RoundedPanel::install(m_idle);
}

void AgentTerminals::setTheme(const Theme &theme)
{
    m_theme = theme;
    QPalette idle = m_idle->palette();   // même fond avant et après le lancement
    idle.setColor(QPalette::Base, theme.panelBackground);
    m_idle->setPalette(idle);
    m_runs->applyTheme(this);
}

void AgentTerminals::showRun(const QString &path, const QString &dir, const QString &idleText)
{
    TerminalPanel *terminal = m_runs->terminal(path, dir);
    if (!terminal) {
        m_idle->setText(idleText);
        setCurrentWidget(m_idle);
        return;
    }
    const bool arrives = indexOf(terminal) < 0;
    m_runs->moveTo(terminal, this);
    if (arrives && terminal->terminalWidth() > width())
        Q_EMIT widthWanted(terminal->terminalWidth());
}

TerminalPanel *AgentTerminals::focusedTerminal() const
{
    auto *terminal = qobject_cast<TerminalPanel *>(currentWidget());
    return terminal && terminal->hasTerminalFocus() ? terminal : nullptr;
}
