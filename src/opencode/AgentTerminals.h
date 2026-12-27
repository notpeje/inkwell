#pragma once

// Pile où se montrent les terminaux d'agents, dans la page du code comme dans l'appli
// « Agents ». Les terminaux sont ceux d'AgentRuns : il n'y en a qu'un par exécution, il passe
// d'une pile à l'autre avec toute sa sortie.

#include "editor/Theme.h"

#include <QStackedWidget>

class AgentRuns;
class QLabel;
class TerminalPanel;

class AgentTerminals : public QStackedWidget
{
    Q_OBJECT

public:
    explicit AgentTerminals(AgentRuns *runs, QWidget *parent = nullptr);

    // Couleurs des terminaux montrés ici, et du fond avant le premier lancement.
    void setTheme(const Theme &theme);
    const Theme &theme() const { return m_theme; }

    // Montre cette exécution, prise à l'autre pile au besoin ; jamais lancée : idleText.
    void showRun(const QString &path, const QString &dir, const QString &idleText);
    // Terminal où l'on tape ; nullptr : aucun.
    TerminalPanel *focusedTerminal() const;

Q_SIGNALS:
    // Le terminal arrivé ici est plus large que la pile : rétréci, il couperait ses lignes.
    void widthWanted(int width);

private:
    AgentRuns *m_runs;
    QLabel *m_idle;   // enfant Qt
    Theme m_theme = Theme::dark();
};
