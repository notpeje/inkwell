#pragma once

// Agents lancés : un terminal par couple agent et dossier, dans une pile affichée par
// AgentPanel. Un seul agent à la fois dans un dossier, MaxRunning en tout.
//
// Commande : opencode run --standalone --agent=<nom> -- <consigne>, sans shell. --standalone
// donne à chaque agent son serveur : il s'arrête avec lui, alors que le serveur partagé
// d'opencode peut continuer le travail après la fermeture du terminal.

#include "config/EditorSettings.h"
#include "config/TerminalSettings.h"
#include "editor/Theme.h"

#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QString>

class QStackedWidget;
class TerminalPanel;

class AgentRuns : public QObject
{
    Q_OBJECT

public:
    enum class State { None, Running, Done };

    static constexpr int MaxRunning = 4;

    // terminals : pile qui les affiche (non propriétaire).
    explicit AgentRuns(QStackedWidget *terminals, QObject *parent = nullptr);

    // Réglage, sinon « opencode » du PATH, sinon ~/.opencode/bin ; vide : introuvable.
    static QString findProgram(const QString &setting);
    // « ~/… » vers le chemin absolu, et l'inverse pour l'affichage.
    static QString expanded(const QString &dir);
    static QString shortened(const QString &dir);
    // Pourquoi ce dossier est refusé ; vide : accepté. Un lien vers « / » ou le dossier
    // personnel est refusé comme eux.
    static QString folderError(const QString &dir);
    static bool isInGit(const QString &dir);
    static QStringList arguments(const QString &agent, const QString &task);

    // Thème des terminaux : fond un peu plus sombre que le texte, comme celui du code (Dracula).
    static Theme terminalTheme(const Theme &theme);

    void setProgram(const QString &setting) { m_program = setting; }
    void applySettings(const TerminalSettings &terminal, const EditorSettings &editor, const Theme &theme);
    void setReservedKeys(const QList<QKeySequence> &keys);

    // path : fichier de l'agent. Message d'erreur, ou vide si l'agent est lancé.
    QString start(const QString &path, const QString &agent, const QString &dir, const QString &task);
    void stop(const QString &path, const QString &dir);
    void stopAll();

    State state(const QString &path, const QString &dir) const;
    TerminalPanel *terminal(const QString &path, const QString &dir) const;   // nullptr : jamais lancé
    int runningCount(const QString &path = {}) const;   // vide : tous
    // Fichiers des agents en cours.
    QStringList runningAgents() const;
    // Oublie le terminal d'un dossier retiré.
    void forget(const QString &path, const QString &dir);
    void renameAgent(const QString &from, const QString &to);

Q_SIGNALS:
    void changed();
    // Un agent s'est arrêté : ses fichiers ont pu changer.
    void finished(const QString &path, const QString &dir);

private:
    struct Run
    {
        QString path;
        QString agent;
        QString dir;   // chemin réel
        TerminalPanel *terminal;   // enfant Qt de la pile
    };

    const Run *find(const QString &path, const QString &dir) const;

    QStackedWidget *m_terminals;
    QList<Run> m_runs;
    QString m_program;
    TerminalSettings m_terminalSettings;
    EditorSettings m_editorSettings;
    Theme m_theme = Theme::dark();
    QList<QKeySequence> m_reserved;
};
