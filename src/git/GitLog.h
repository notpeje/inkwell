#pragma once

// Historique du dépôt pour le graphe Git, lu avec la commande git (QProcess, sans bloquer) :
//   git --no-optional-locks log --all --topo-order --decorate=full --max-count=N -z --format=…
// (références en nom complet : refs/heads/…, refs/remotes/…, tag: refs/tags/…).
// Champs séparés par U+001F, commits par NUL. Une commande à la fois ; une relecture
// demandée pendant la lecture est relancée à la fin. Rien n'est lu avant le premier
// reload() (graphe ouvert à la demande).

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

class QProcess;

class GitLog : public QObject
{
    Q_OBJECT

public:
    struct Commit
    {
        QString oid;
        QStringList parents;   // premier parent d'abord ; vide pour une racine
        QString author;
        qint64 time = 0;       // date d'auteur, secondes depuis 1970
        QStringList refs;      // « HEAD -> refs/heads/main », « tag: refs/tags/v1 »…
        QString subject;
        bool operator==(const Commit &) const = default;
    };

    // Commits lus au plus (les plus récents, ordre topologique).
    static constexpr int MaxCount = 2000;

    explicit GitLog(QObject *parent = nullptr);
    ~GitLog() override;

    // Sortie de git log au format de arguments().
    static QList<Commit> parse(const QByteArray &output);
    static QStringList arguments(int maxCount = MaxCount);

    // Racine du dépôt (vide : plus de dépôt, historique vidé).
    void setDir(const QString &dir);
    QString dir() const { return m_dir; }
    // Relit l'historique ; loaded() suit, même s'il n'a pas changé.
    void reload();
    bool isLoading() const { return m_process != nullptr; }

    const QList<Commit> &commits() const { return m_commits; }
    // Dernière erreur de git (vide si la lecture a réussi).
    QString error() const { return m_error; }

Q_SIGNALS:
    // Lecture finie ; changed : l'historique n'est plus le même qu'avant.
    void loaded(bool changed);

private:
    void onFinished(QProcess *process);
    void stop();

    QString m_dir;
    QList<Commit> m_commits;
    QString m_error;
    QProcess *m_process = nullptr;   // commande en cours, enfant de l'objet
    bool m_pending = false;
    bool m_changed = false;          // historique changé depuis le dernier loaded()
};
