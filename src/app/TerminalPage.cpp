#include "app/TerminalPage.h"

#include "app/KeymapManager.h"
#include "config/Config.h"
#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"
#include "editor/Theme.h"
#include "terminal/ScriptRunner.h"
#include "terminal/TerminalPanel.h"
#include "ui/SidePages.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QSplitter>

#include <optional>

TerminalPage::TerminalPage(const Config *config, const KeymapManager *keymap, EditorColumns *columns, SidePages *pages,
                           QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_keymap(keymap)
    , m_columns(columns)
    , m_pages(pages)
{
}

bool TerminalPage::hasFocus() const
{
    return m_panel && m_panel->hasTerminalFocus();
}

TerminalPanel *TerminalPage::ensurePanel()
{
    if (m_panel)
        return m_panel;
    m_panel = new TerminalPanel(m_pages->splitter());
    m_pages->add(m_panel, QPalette::NoRole);   // QTermWidget peint son fond
    applySettings();
    connect(m_panel, &TerminalPanel::outputReceived, this, &TerminalPage::outputReceived);
    // exit ou ctrl-d : le panneau se ferme, le prochain ctrl-` relance un shell.
    connect(m_panel, &TerminalPanel::shellFinished, this, [this] {
        const bool hadFocus = m_panel->isAncestorOf(QApplication::focusWidget());
        m_panel->hide();
        if (hadFocus || !QApplication::focusWidget())
            Q_EMIT editorFocusRequested();
    });
    return m_panel;
}

void TerminalPage::applySettings()
{
    if (!m_panel)
        return;
    m_panel->applySettings(m_config->terminal(), m_config->editor(), Theme::byName(m_config->themeName()));
    m_panel->setReservedKeys(m_keymap->shortcuts(QStringLiteral("terminal:toggle"))
                             + m_keymap->shortcuts(QStringLiteral("terminal:focus"))
                             + m_keymap->shortcuts(QStringLiteral("notebook:toggle")));
}

void TerminalPage::show(const QString &dir)
{
    TerminalPanel *panel = ensurePanel();
    // Largeur gardée d'une fois à l'autre : rétréci, le terminal couperait ses lignes.
    m_pages->open(panel, panel->terminalWidth());
    if (!panel->isRunning())
        panel->start(dir.isEmpty() ? QDir::homePath() : dir);
    panel->focusTerminal();
}

void TerminalPage::toggle(const QString &dir)
{
    if (m_panel && m_panel->isVisible())
        m_pages->close(m_panel);
    else
        show(dir);
}

void TerminalPage::toggleFocus(const QString &dir)
{
    if (m_panel && m_panel->isVisible() && hasFocus())
        Q_EMIT editorFocusRequested();
    else
        show(dir);
}

void TerminalPage::changeDir(const QString &dir)
{
    if (m_panel && m_panel->isRunning() && !m_panel->changeDir(dir))
        Q_EMIT message(tr("Terminal occupé : il reste dans son dossier"), MessageTime::Normal);
}

bool TerminalPage::checkScript(const EditorTab *editor)
{
    if (editor && ScriptRunner::supports(editor->language()))
        return true;
    Q_EMIT message(tr("Exécution : fichiers Python et Bash seulement"), MessageTime::Short);
    return false;
}

void TerminalPage::runScript(const QString &projectDir, const QString &dir)
{
    EditorTab *editor = m_columns->currentEditor();
    if (!checkScript(editor))
        return;
    if (editor->isModified() || editor->isUntitled() || !QFileInfo::exists(editor->filePath())) {
        // Enregistré sous un autre nom : le langage a pu changer.
        if (!m_columns->save(editor) || !checkScript(editor))
            return;
    }
    const std::optional<QString> command =
        ScriptRunner::command(editor->language(), editor->filePath(), editor->text(0).trimmed(), projectDir);
    if (!command) {
        Q_EMIT message(tr("Script non lancé : caractère de contrôle dans son nom ou sa ligne #!"), MessageTime::Long);
        return;
    }
    // Sans projet, dossier du script : il vient peut-être d'être enregistré.
    show(dir.isEmpty() ? QFileInfo(editor->filePath()).absolutePath() : dir);
    if (!m_panel->run(*command))
        Q_EMIT message(tr("Terminal occupé : script non lancé"), MessageTime::Normal);
}
