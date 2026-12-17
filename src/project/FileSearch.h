#pragma once

// Recherche dans les fichiers d'un dossier, récursive, dans un fil de fond (QThread) :
// l'interface reste fluide. Les résultats arrivent fichier par fichier (fileFound),
// dans l'ordre des chemins, puis finished.
//
// Sont écartés : les dossiers ignorés (.git, build, node_modules…), les liens vers des
// dossiers (pas de boucle), les fichiers trop gros, binaires ou qui ne sont pas de l'UTF-8.
// Les fichiers ouverts sont lus dans l'éditeur (texte non enregistré compris).

#include "editor/SearchPattern.h"
#include "editor/TextSearch.h"
#include "project/SearchHits.h"

#include <QHash>
#include <QObject>
#include <QStringList>

#include <atomic>
#include <functional>
#include <memory>

class QThread;

class FileSearch : public QObject
{
    Q_OBJECT

public:
    struct Request
    {
        QString root;                       // dossier où chercher
        TextSearch::Options options;
        QHash<QString, QString> openTexts;  // chemin normalisé → texte de l'éditeur
        QStringList skippedSuffixes = {};   // fins de nom laissées de côté (dessins du cahier)
    };

    struct Summary
    {
        int filesSearched = 0;
        int filesMatched = 0;
        int hits = 0;
        bool truncated = false;   // HitLimit atteint
        bool cancelled = false;
    };

    static constexpr int HitLimit = 10000;
    static constexpr qint64 MaxFileSize = 2 * 1024 * 1024;

    explicit FileSearch(QObject *parent = nullptr);
    ~FileSearch() override;

    // Lance la recherche (annule celle en cours). Résultats par signaux.
    void start(const Request &request);
    // Arrête la recherche en cours et attend la fin du fil ; ses résultats sont ignorés.
    void cancel();
    bool isRunning() const;

    // Noms de dossiers jamais parcourus.
    static const QStringList &ignoredNames();
    // Fichiers où chercher, dans l'ordre des chemins (dossiers ignorés écartés ; liens :
    // ni vers un dossier, ni vers un fichier hors de la racine).
    // limit >= 0 : le parcours s'arrête à ce nombre de fichiers.
    static QStringList collectFiles(const QString &root, const std::atomic<bool> *cancel = nullptr,
                                    int limit = -1);
    // Texte d'un fichier : vide et false s'il est trop gros, binaire ou pas en UTF-8.
    static bool readText(const QString &path, QString *text, QString *error = nullptr);
    // Occurrences d'un texte (au plus limit) avec ligne, colonne et texte de la ligne.
    static QList<SearchHit> hitsIn(const QString &text, const SearchPattern &pattern, int limit);
    // Recherche complète, sans fil : onFile reçoit chaque fichier qui a des occurrences
    // (liens symboliques sautés : leur cible est cherchée pour elle-même).
    static Summary run(const Request &request, const std::atomic<bool> &cancel,
                       const std::function<void(const FileHits &)> &onFile);
    // Remplace dans un fichier du disque (écriture atomique) ; renvoie le nombre de
    // remplacements, -1 en cas d'erreur (lien symbolique refusé).
    static int replaceInFile(const QString &path, const SearchPattern &pattern, const QString &replacement,
                             QString *error = nullptr);

Q_SIGNALS:
    void fileFound(const FileHits &hits);
    void finished(const FileSearch::Summary &summary);

private:
    std::unique_ptr<QThread> m_thread;
    std::atomic<bool> m_cancel{false};
    int m_generation = 0;   // résultats d'une recherche annulée : ignorés
};

Q_DECLARE_METATYPE(FileSearch::Summary)
