#pragma once

// Modifications à afficher sous le graphe Git, lues avec la commande git (QProcess, sans
// bloquer), à la demande :
// - un commit : `git show --stat --patch <oid>` (suite du message, fichiers, diff ; le sujet,
//   l'auteur et la date, déjà dans GitLog, sont montrés par la page ; une
//   fusion est montrée par rapport à son premier parent) ;
// - les modifications en cours : `git diff HEAD --stat --patch` (`--cached` avant le
//   premier commit), puis les fichiers non suivis (`git ls-files --others
//   --exclude-standard`).
// Une seule lecture à la fois : une nouvelle demande abandonne la précédente. Au-delà de
// MaxBytes, la sortie est coupée avec un message.

#include "git/GitCommand.h"

#include <QObject>
#include <QString>
#include <QStringList>

class GitShow : public QObject
{
    Q_OBJECT

public:
    static constexpr qsizetype MaxBytes = 2 * 1024 * 1024;

    explicit GitShow(QObject *parent = nullptr);

    static QStringList commitArguments(const QString &oid);
    // hasHead : faux avant le premier commit.
    static QStringList workingArguments(bool hasHead);
    // Texte ajouté après le diff pour les fichiers non suivis (vide s'il n'y en a pas) ;
    // output : sortie de `git ls-files --others --exclude-standard -z`.
    static QString untrackedText(const QByteArray &output);

    // Racine du dépôt (vide : rien à lire).
    void setDir(const QString &dir);
    QString dir() const { return m_dir; }

    void showCommit(const QString &oid);
    void showWorkingChanges(bool hasHead);
    void stop();
    bool isLoading() const { return m_command.isRunning(); }

    // Dernier texte lu (diff, ou message d'erreur de git).
    QString text() const { return m_text; }

Q_SIGNALS:
    void shown(const QString &text);

private:
    enum class Step { Commit, WorkingDiff, Untracked };

    void start(Step step, const QStringList &args);
    void onFinished(const GitCommand::Result &result);
    void finish(const QString &text);

    QString m_dir;
    QString m_text;
    GitCommand m_command;            // une lecture à la fois
    Step m_step = Step::Commit;
    QByteArray m_diff;               // diff des modifications en cours, avant les non suivis
};
