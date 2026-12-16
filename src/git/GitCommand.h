#pragma once

// Une commande git lancée sans bloquer (QProcess enfant de l'objet), avec les garde-fous
// de GitSafety. Deux processus à la suite, sans jamais attendre dans la boucle d'événements :
//   1. `git config -z --show-scope --get-regexp …` dans le dossier : filtres, programmes de
//      signature et hooks du dépôt (lire la config n'exécute rien) ;
//   2. la commande demandée, filtres neutralisés par l'environnement, options fixes devant.
// La config est relue à chaque commande : une inclusion (include.path) peut pointer vers un
// fichier suivi, qu'un changement de branche modifie.
//
// Une commande à la fois : start() abandonne celle en cours (sans signal). finished() est
// émis une fois par commande menée à son terme ; pendant start() si git est introuvable ou
// le dossier vide (jamais lancé dans le dossier courant), plus tard sinon. Au-delà de maxOutput octets, la sortie est coupée à la dernière ligne
// entière et git est arrêté (résultat réussi, truncated vrai).

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <utility>

class QProcess;

class GitCommand : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        bool started = false;    // git a démarré (faux : introuvable, non exécutable)
        bool exited = false;     // … et s'est terminé seul (ni planté ni tué)
        int exitCode = -1;
        QByteArray output;       // sortie standard (coupée si truncated)
        QByteArray errors;       // sortie d'erreur
        bool truncated = false;  // sortie coupée à maxOutput
        bool ok() const { return exited && exitCode == 0; }
    };

    explicit GitCommand(QObject *parent = nullptr);
    ~GitCommand() override;

    // Lance git dans dir ; maxOutput : taille maximale de la sortie (0 : sans limite).
    void start(const QString &dir, const QStringList &args, qsizetype maxOutput = 0);
    // Abandonne la commande en cours : processus tué, aucun signal.
    void stop();
    bool isRunning() const { return m_process != nullptr; }

Q_SIGNALS:
    void finished(const GitCommand::Result &result);

private:
    using Setting = std::pair<QString, QString>;

    // Processus enfant branché sur cet objet ; onEnd appelé à sa fin (ou s'il ne démarre pas).
    QProcess *spawn(void (GitCommand::*onEnd)(QProcess *));
    void onConfigEnd(QProcess *config);
    void startGit(const QList<Setting> &settings);
    void onReadyRead();
    // Coupe output à maxOutput, à la dernière ligne entière ; vrai si elle a été coupée.
    bool clip(QByteArray &output) const;
    void onGitEnd(QProcess *process);
    // Processus détaché de l'objet, tué s'il tourne encore, détruit une fois fini.
    void discard(QProcess *process);
    // Fin de la commande : processus abandonné (discard), puis finished().
    void finish(Result result);

    QProcess *m_process = nullptr;   // processus en cours (config ou git), enfant de l'objet
    QString m_dir;
    QStringList m_args;
    qsizetype m_maxOutput = 0;
    QByteArray m_output;
};
