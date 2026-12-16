#include "terminal/TerminalPanel.h"

#include "editor/CodeFont.h"

#include <qtermwidget.h>

#include <QApplication>
#include <QKeyEvent>
#include <QScrollBar>
#include <QVBoxLayout>

TerminalPanel::TerminalPanel(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    setFocusPolicy(Qt::NoFocus);
}

TerminalPanel::~TerminalPanel() = default;

QString TerminalPanel::shellProgram(const TerminalSettings &settings)
{
    if (!settings.shell.isEmpty())
        return settings.shell;
    const QString shell = qEnvironmentVariable("SHELL");
    return shell.isEmpty() ? QStringLiteral("/bin/bash") : shell;
}

QString TerminalPanel::colorScheme(const TerminalSettings &settings, const Theme &theme, const QString &dir)
{
    if (!settings.colorScheme.isEmpty())
        return settings.colorScheme;
    const QString path = TerminalColorScheme::ensureFile(theme, dir);
    if (!path.isEmpty())
        return path;
    return theme.isDark ? QStringLiteral("DarkPastels") : QStringLiteral("BlackOnWhite");
}

QFont TerminalPanel::font(const TerminalSettings &terminal, const EditorSettings &editor)
{
    const int size = terminal.fontSize > 0 ? terminal.fontSize : editor.fontSize;
    if (!terminal.fontFamily.isEmpty())
        return CodeFont::font(terminal.fontFamily, size);
    return CodeFont::withoutLigatures(CodeFont::font(editor.fontFamily, size));
}

bool TerminalPanel::keyGoesToShell(const QKeyEvent *event, const QList<QKeySequence> &reserved)
{
    const Qt::KeyboardModifiers mods = event->modifiers() & ~Qt::KeypadModifier;
    if (reserved.contains(QKeySequence(QKeyCombination(mods, Qt::Key(event->key())))))
        return false;
    return (mods & (Qt::ControlModifier | Qt::ShiftModifier)) != (Qt::ControlModifier | Qt::ShiftModifier);
}

void TerminalPanel::start(const QString &dir)
{
    if (m_term)
        return;
    m_term = new QTermWidget(0, this);   // 0 : shell lancé plus bas, une fois réglé
    m_term->setShellProgram(shellProgram(m_settings));
    m_term->setWorkingDirectory(dir);
    // Ajouté à l'environnement du processus : couleurs 256 pour vim, ls, git…
    m_term->setEnvironment({QStringLiteral("TERM=xterm-256color"), QStringLiteral("COLORTERM=truecolor")});
    m_term->setScrollBarPosition(QTermWidget::ScrollBarRight);
    m_term->setHistorySize(10000);
    m_term->setBlinkingCursor(false);
    m_term->setMargin(12);
    applyLook();
    layout()->addWidget(m_term);

    // L'affichage reçoit le focus et les frappes (focus proxy du QTermWidget).
    m_display = m_term->focusProxy() ? m_term->focusProxy() : m_term;
    m_display->installEventFilter(this);
    connect(m_term, &QTermWidget::finished, this, &TerminalPanel::onFinished);
    connect(m_term, &QTermWidget::receivedData, this, &TerminalPanel::outputReceived);
    m_term->startShellProgram();
}

void TerminalPanel::onFinished()
{
    // Émis depuis la session du terminal : destruction différée.
    if (m_display)
        m_display->removeEventFilter(this);
    m_display = nullptr;
    if (m_term)
        m_term->deleteLater();
    m_term = nullptr;
    Q_EMIT shellFinished();
}

void TerminalPanel::applySettings(const TerminalSettings &terminal, const EditorSettings &editor, const Theme &theme)
{
    m_settings = terminal;
    m_editorSettings = editor;
    m_theme = theme;
    if (m_term)
        applyLook();
}

void TerminalPanel::applyLook()
{
    m_term->setColorScheme(colorScheme(m_settings, m_theme));
    m_term->setTerminalFont(font(m_settings, m_editorSettings));
    // Barre de défilement de la couleur du terminal (un schéma choisi dans config.json a un
    // fond que l'on ne connaît pas : elle garde alors celle des panneaux).
    QPalette palette = QApplication::palette();
    if (m_settings.colorScheme.isEmpty())
        palette.setColor(QPalette::Base, m_theme.panelBackground);
    for (QScrollBar *bar : m_term->findChildren<QScrollBar *>())
        bar->setPalette(palette);
}

QString TerminalPanel::shellQuote(const QString &path)
{
    QString quoted = path;
    quoted.replace(QLatin1Char('\''), QLatin1String("'\\''"));
    return QLatin1Char('\'') + quoted + QLatin1Char('\'');
}

bool TerminalPanel::changeDir(const QString &dir)
{
    if (!m_term || m_term->getForegroundProcessId() != m_term->getShellPID())
        return false;
    // Espace devant : hors de l'historique de bash (HISTCONTROL=ignorespace / ignoreboth).
    m_term->sendText(QStringLiteral(" cd -- %1\n").arg(shellQuote(dir)));
    return true;
}

void TerminalPanel::focusTerminal()
{
    if (m_term)
        m_term->setFocus(Qt::ShortcutFocusReason);
}

bool TerminalPanel::hasTerminalFocus() const
{
    const QWidget *focus = QApplication::focusWidget();
    return m_term && focus && (focus == m_term || m_term->isAncestorOf(focus));
}

void TerminalPanel::copy()
{
    if (m_term)
        m_term->copyClipboard();
}

void TerminalPanel::paste()
{
    if (m_term)
        m_term->pasteClipboard();
}

bool TerminalPanel::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != m_display || (event->type() != QEvent::ShortcutOverride && event->type() != QEvent::KeyPress))
        return QWidget::eventFilter(watched, event);
    auto *key = static_cast<QKeyEvent *>(event);
    if (event->type() == QEvent::ShortcutOverride) {
        // Accepté : pas de raccourci de la fenêtre, la frappe arrive au terminal.
        if (keyGoesToShell(key, m_reserved))
            event->accept();
        return false;
    }
    // ctrl-shift-c / ctrl-shift-v : copier / coller, comme les terminaux du bureau.
    const Qt::KeyboardModifiers mods = key->modifiers() & ~Qt::KeypadModifier;
    if (mods == (Qt::ControlModifier | Qt::ShiftModifier)) {
        if (key->key() == Qt::Key_C) {
            copy();
            return true;
        }
        if (key->key() == Qt::Key_V) {
            paste();
            return true;
        }
    }
    return false;
}
