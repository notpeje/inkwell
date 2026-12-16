#pragma once

// Fichiers modifiés du dépôt, pour les relire, les indexer et les commiter (GitChangesView).
//
// Le dépôt n'est pas de confiance (voir GitSafety) :
// - indexer : `git update-index`, qui prend des chemins exacts et ne lance rien d'autre ;
// - différences : `git diff HEAD` sans programme externe, sous-modules résumés ; un fichier
//   nouveau est lu ici, s'il est ordinaire (ni lien suivi, ni tube) et pas trop gros ;
// - commiter : les hooks ne sont pas lancés (ni pre-commit ni les autres), même voulus.

#include "git/GitCommand.h"
#include "git/GitRepository.h"

#include <QList>
#include <QObject>
#include <QString>

class GitChanges : public QObject
{
    Q_OBJECT

public:
    static constexpr qsizetype MaxBytes = 2 * 1024 * 1024;

    enum class Staged { No, Partly, Yes };

    struct File
    {
        QString path;                       // relatif à la racine du dépôt
        GitRepository::FileStatus status;
        Staged staged = Staged::No;
        bool operator==(const File &) const = default;
        bool isUntracked() const { return status.index == '?'; }
        // Dépôt imbriqué, non suivi : pas indexable ici.
        bool isFolder() const { return path.endsWith(QLatin1Char('/')); }
    };

    explicit GitChanges(QObject *parent = nullptr);

    // Fichiers changés, par chemin (ignorés exclus).
    static QList<File> filesFrom(const GitRepository::Status &status);
    static QStringList diffArguments(const QString &path);
    static QStringList commitArguments(const QString &message);
    // Texte d'un fichier nouveau, présenté comme un diff (tout est ajouté).
    static QString newFileText(const QString &absolutePath);

    void setDir(const QString &dir);
    QString dir() const { return m_dir; }

    // Relit la liste ; filesChanged() si elle diffère.
    void reload();
    const QList<File> &files() const { return m_files; }
    bool hasStaged() const;
    bool isBusy() const { return m_command.isRunning(); }

    void setStaged(const QStringList &paths, bool staged);
    void commit(const QString &message);

    // Lit les différences d'un fichier avec le dernier commit ; diffReady ensuite.
    void requestDiff(const File &file);

Q_SIGNALS:
    void filesChanged();
    void diffReady(const QString &path, const QString &text);
    void committed();
    // Échec d'une indexation ou d'un commit.
    void failed(const QString &error);

private:
    enum class Step { None, Status, Write, Commit };

    void next();
    void onFinished(const GitCommand::Result &result);

    QString m_dir;
    QList<File> m_files;
    bool m_hasHead = false;
    GitCommand m_command;            // liste, indexation et commit, dans l'ordre
    Step m_step = Step::None;
    QList<QStringList> m_writes;     // indexations en attente
    QString m_message;               // commit en attente
    bool m_reload = false;
    GitCommand m_diff;               // à part : la lecture n'attend pas
    QString m_diffPath;
};
