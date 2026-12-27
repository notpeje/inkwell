#pragma once

// Agents lancés dans la fenêtre : un terminal par couple agent et dossier, montré par une
// AgentTerminals (page du code ou appli « Agents »). Un seul agent à la fois dans un dossier,
// MaxRunning en tout.
//
// Commande : opencode run --standalone --agent=<nom> -- <consigne>, sans shell. --standalone
// donne à chaque agent son serveur : il s'arrête avec lui, alors que le serveur partagé
// d'opencode peut continuer le travail après la fermeture du terminal.

#include "config/EditorSettings.h"
#include "config/TerminalSettings.h"
#include "editor/Theme.h"
#include "opencode/AgentCatalog.h"

#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

class AgentTerminals;
class QWidget;
class TerminalPanel;

class AgentRuns : public QObject
{
    Q_OBJECT

public:
    enum class State { None, Running, Done };

    static constexpr int MaxRunning = 4;

    using Confirm = std::function<bool(const QString &question)>;

    explicit AgentRuns(QWidget *window);

    // Réglage, sinon « opencode » du PATH, sinon ~/.opencode/bin ; vide : introuvable.
    static QString findProgram(const QString &setting);
    // « ~/… » vers le chemin absolu, et l'inverse pour l'affichage.
    static QString expanded(const QString &dir);
    static QString shortened(const QString &dir);
    // Pourquoi ce dossier est refusé ; vide : accepté. Un lien vers « / » ou le dossier
    // personnel est refusé comme eux.
    static QString folderError(const QString &dir);
    static bool isInGit(const QString &dir);
    // Chemin sans lien : deux écritures d'un même dossier se valent.
    static QString realDir(const QString &dir);
    // Agents que opencode trouverait dans ce dossier, avant ceux qui valent partout.
    static QStringList localAgents(const QString &folder);
    static QStringList arguments(const QString &agent, const QString &task);

    // Thème des terminaux : fond un peu plus sombre que le texte, comme celui du code.
    static Theme terminalTheme(const Theme &theme);

    void setProgram(const QString &setting) { m_program = setting; }
    void applySettings(const TerminalSettings &terminal, const EditorSettings &editor);
    // Couleurs de cette pile, pour les terminaux qu'elle montre.
    void applyTheme(const AgentTerminals *host);
    void setReservedKeys(const QList<QKeySequence> &keys);

    // Message d'erreur, ou vide si l'agent est lancé ; son terminal est alors montré par host.
    QString start(const AgentCatalog::Entry &agent, const QString &dir, const QString &task, AgentTerminals *host);
    // Le lance dans ces dossiers, sauf là où opencode prendrait un autre agent du même nom.
    // Ce qu'il faut en dire ; vide : tout est parti.
    QStringList launch(const AgentCatalog::Entry &agent, const QStringList &folders, const QString &task,
                       AgentTerminals *host);
    void stop(const QString &path, const QString &dir);
    void stopAll();

    State state(const QString &path, const QString &dir) const;
    TerminalPanel *terminal(const QString &path, const QString &dir) const;   // nullptr : jamais lancé
    void moveTo(TerminalPanel *terminal, AgentTerminals *host);
    int runningCount(const QString &path = {}) const;   // vide : tous
    // Agent en cours dans ce dossier, tel que lancé ; vide : aucun.
    std::optional<AgentCatalog::Entry> runningIn(const QString &dir) const;
    // Agents lancés, en cours ou finis, tels qu'au lancement ; un seul par fichier.
    QList<AgentCatalog::Entry> launched() const;
    // Fichiers des agents en cours.
    QStringList runningAgents() const;
    // Projets des agents en cours qui ne valent pas partout.
    QStringList runningProjects() const;
    // Fichier du dernier agent lancé dans ce dossier ; vide : aucun.
    QString lastAgent(const QString &dir) const { return m_last.value(realDir(dir)); }
    // Lancements faits dans ce dossier : dit s'il y en a eu un nouveau, même du même agent.
    int launchCount(const QString &dir) const { return m_launches.value(realDir(dir)); }
    // Oublie le terminal d'un dossier retiré.
    void forget(const QString &path, const QString &dir);
    void renameAgent(const QString &from, const QString &to);

    // Avant de fermer la fenêtre : demande s'il faut arrêter les agents en cours.
    bool confirmClose();
    void setConfirm(Confirm confirm) { m_confirm = std::move(confirm); }

Q_SIGNALS:
    void changed();
    // Un agent s'est arrêté : ses fichiers ont pu changer.
    void finished(const QString &agent, const QString &dir);
    // Un agent écrit dans son terminal : il a pu changer des fichiers.
    void outputReceived();

private:
    struct Run
    {
        AgentCatalog::Entry agent;   // tel qu'au dernier lancement
        QString dir;                 // chemin réel
        TerminalPanel *terminal;   // enfant Qt de la pile qui l'a montré en dernier
        Theme theme;               // celui de cette pile
    };

    const Run *find(const QString &path, const QString &dir) const;

    QWidget *m_window;
    QList<Run> m_runs;
    QHash<QString, QString> m_last;   // dossier → fichier d'agent
    QHash<QString, int> m_launches;   // par dossier
    Confirm m_confirm;
    QString m_program;
    TerminalSettings m_terminalSettings;
    EditorSettings m_editorSettings;
    QList<QKeySequence> m_reserved;
};
