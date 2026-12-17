#pragma once

// Index du cahier : fichiers, liens, tags et propriétés de chaque note. Construit en tâche de
// fond, gardé dans un fichier (cache) : ensuite, seules les notes changées sont relues.
//
// Chemins relatifs à la racine du cahier. Le dossier des modèles est laissé de côté : un lien
// ne mène jamais à un modèle.

#include "notebook/WikiLinks.h"

#include <QHash>
#include <QMap>
#include <QObject>

#include <atomic>
#include <memory>

class QThread;

class NoteIndex : public QObject
{
    Q_OBJECT

public:
    struct Note
    {
        qint64 modified = 0;   // date et taille du fichier lu
        qint64 size = -1;
        WikiLinks::Content content;
    };
    using Notes = QMap<QString, Note>;

    struct Change   // liens d'une note à réécrire : ancienne cible → nouvelle
    {
        QString note;
        QHash<QString, QString> targets;
    };

    // skippedFolder : dossier de la racine à ignorer.
    NoteIndex(const QString &root, const QString &cachePath, const QString &skippedFolder, QObject *parent = nullptr);
    ~NoteIndex() override;

    // Relit ce qui a changé, en tâche de fond ; redemandé pendant un parcours : refait après.
    void refresh();
    // Index utilisable tout de suite : parcours fait sur place s'il n'est pas prêt.
    void ensureReady();
    // Un fichier vient d'être écrit ou créé (chemin absolu).
    void updateFile(const QString &path);
    bool isReady() const { return m_ready; }

    const Notes &notes() const { return m_notes; }
    QStringList files() const { return m_files; }
    QStringList tags() const;

    QString relative(const QString &path) const;
    QString absolute(const QString &relative) const;

    // Fichier visé par un lien écrit dans la note from ; vide : aucun. Sans casse ; plusieurs
    // du même nom : celui du même dossier, sinon le moins profond.
    QString resolve(const QString &target, const QString &from) const;
    // Texte le plus court qui mène à ce fichier : son nom, ou son chemin s'il y en a deux.
    QString linkText(const QString &file) const;
    // Notes qui ont un lien vers ce fichier.
    QStringList backlinks(const QString &file) const;

    // Fichier ou dossier renommé (déjà fait sur le disque) : met l'index à jour et renvoie les
    // liens à réécrire pour que chacun mène au même fichier qu'avant.
    QList<Change> rename(const QString &from, const QString &to);

Q_SIGNALS:
    void updated();
    // Une note déjà connue a été relue (updateFile).
    void noteChanged(const QString &file);

private:
    struct Scan
    {
        Notes notes;
        QStringList files;
    };
    static Scan scan(const QString &root, const QString &skipped, const Notes &known, const std::atomic<bool> *cancel);
    static Notes readCache(const QString &path);
    static void writeCache(const QString &path, const Notes &notes);
    static bool readNote(const QString &path, Note *note);
    static QString key(const QString &text);

    bool isSkipped(const QString &relative) const;
    void take(Scan scan);
    void addName(const QString &file);
    void rebuildNames();
    void stop();

    QString m_root;
    QString m_cachePath;
    QString m_skipped;
    Notes m_notes;
    QStringList m_files;
    QHash<QString, QStringList> m_byName;   // nom (key) → chemins
    QHash<QString, QString> m_byPath;       // chemin (key) → chemin
    bool m_ready = false;
    bool m_again = false;                   // à refaire après le parcours en cours
    int m_generation = 0;
    std::atomic<bool> m_cancel{false};
    std::unique_ptr<QThread> m_thread;
};
