#pragma once

// Liste des fichiers du projet pour la recherche floue (ctrl-p), construite à la demande :
// rien n'est parcouru avant le premier refresh(). Le parcours a lieu dans un fil de fond ;
// la liste précédente reste disponible pendant qu'une nouvelle se construit.
//
// Mêmes exclusions que la recherche dans les fichiers (FileSearch::ignoredNames : .git,
// build, node_modules…), liens vers des dossiers non suivis ; au plus FileLimit fichiers.

#include <QObject>
#include <QStringList>

#include <atomic>
#include <memory>

class QThread;

class ProjectIndex : public QObject
{
    Q_OBJECT

public:
    static constexpr int FileLimit = 100000;

    struct Scan
    {
        QStringList files;        // chemins relatifs à la racine, dans l'ordre des chemins
        bool truncated = false;   // FileLimit atteint
    };

    explicit ProjectIndex(QObject *parent = nullptr);
    ~ProjectIndex() override;

    // Change de racine : la liste est vidée, rien n'est parcouru (voir refresh).
    // Même racine qu'avant : rien ne change.
    void setRoot(const QString &dir);
    QString root() const { return m_root; }

    // Lance un parcours en fond (rien si aucune racine ou si un parcours est en cours).
    void refresh();
    // Arrête le parcours en cours et attend la fin du fil.
    void cancel();

    bool isRunning() const;
    // Au moins un parcours fini pour cette racine.
    bool isReady() const { return m_ready; }
    bool isTruncated() const { return m_truncated; }
    QStringList files() const { return m_files; }
    // Chemin absolu d'un chemin relatif de files().
    QString absolutePath(const QString &relative) const;

    // Parcours complet, sans fil.
    static Scan scan(const QString &root, const std::atomic<bool> *cancel = nullptr);

Q_SIGNALS:
    // Un parcours vient de finir : files() est à jour.
    void updated();

private:
    QString m_root;
    QStringList m_files;
    bool m_ready = false;
    bool m_truncated = false;
    std::unique_ptr<QThread> m_thread;
    std::atomic<bool> m_cancel{false};
    int m_generation = 0;   // résultat d'un parcours annulé ou d'une autre racine : ignoré
};
