#pragma once

// Branches du dépôt, pour changer de branche depuis la barre d'état (BranchSelector),
// lues et changées avec la commande git (QProcess, sans bloquer), à la demande :
// - liste : `git for-each-ref refs/heads refs/remotes` (branche actuelle, amont) ; les
//   distantes déjà suivies par une branche locale et les `origin/HEAD` sont écartées ;
// - changement : `git switch <branche>`, `git switch --track <distante>` (crée la branche
//   locale qui la suit), `git switch -c <nom>` (nouvelle branche depuis HEAD).
// Une seule commande à la fois : une nouvelle demande abandonne la précédente. Le dépôt
// (GitRepository) voit le changement de HEAD tout seul, par sa surveillance de .git.

#include "git/GitCommand.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

class GitBranches : public QObject
{
    Q_OBJECT

public:
    struct Branch
    {
        QString name;       // « main », ou « origin/main » pour une distante
        bool remote = false;
        bool current = false;
        QString upstream;   // branche amont d'une branche locale ; vide sinon
        bool operator==(const Branch &) const = default;
    };

    explicit GitBranches(QObject *parent = nullptr);

    static QStringList listArguments();
    // Sortie de listArguments() : locales puis distantes, dans l'ordre des noms.
    static QList<Branch> parse(const QByteArray &output);
    // Arguments de git pour passer sur une branche (locale ou distante) ou en créer une.
    static QStringList switchArguments(const Branch &branch);
    static QStringList createArguments(const QString &name);
    // Message de git réduit à sa première ligne, sans « error: » / « fatal: ».
    static QString errorMessage(const QByteArray &stderrOutput);

    // Racine du dépôt (vide : rien à lire).
    void setDir(const QString &dir);
    QString dir() const { return m_dir; }

    void list();
    void switchTo(const Branch &branch);
    void create(const QString &name);
    void stop();
    bool isRunning() const { return m_command.isRunning(); }

Q_SIGNALS:
    void listed(const QList<GitBranches::Branch> &branches);
    // Fin d'un switchTo / create ; error : message de git si ok est faux.
    void switched(bool ok, const QString &error);

private:
    enum class Kind { List, Switch };

    void start(Kind kind, const QStringList &args);
    void onFinished(const GitCommand::Result &result);
    void fail(const QString &error);

    QString m_dir;
    GitCommand m_command;            // une commande à la fois
    Kind m_kind = Kind::List;
};
