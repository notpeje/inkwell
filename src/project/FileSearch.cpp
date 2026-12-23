#include "project/FileSearch.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStringDecoder>
#include <QThread>

namespace {

const QByteArray utf8Bom("\xEF\xBB\xBF");

// Octets d'un fichier, ou false s'il ne faut pas y chercher (trop gros, binaire).
bool readBytes(const QString &path, QByteArray *bytes, QString *error)
{
    QFile file(path);
    if (file.size() > FileSearch::MaxFileSize) {
        if (error)
            *error = QObject::tr("fichier trop gros");
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    *bytes = file.readAll();
    // Un octet nul au début : fichier binaire (comme git).
    if (bytes->left(8000).contains('\0')) {
        if (error)
            *error = QObject::tr("fichier binaire");
        return false;
    }
    return true;
}

bool decode(const QByteArray &bytes, QString *text, QString *error)
{
    QStringDecoder decoder(QStringDecoder::Utf8);   // BOM initial retiré
    *text = decoder(bytes);
    if (decoder.hasError()) {
        text->clear();
        if (error)
            *error = QObject::tr("pas en UTF-8");
        return false;
    }
    return true;
}

// Vrai si le lien pointe vers un fichier du projet (canonicalRoot : chemin canonique de
// la racine). Un lien vers l'extérieur (~/.ssh, /etc…) n'est ni lu ni réécrit.
bool linksInside(const QFileInfo &fi, const QString &canonicalRoot)
{
    const QString target = fi.canonicalFilePath();
    if (target.isEmpty() || canonicalRoot.isEmpty())
        return false;
    // Racine « / » : déjà terminée par la barre.
    const QString prefix = canonicalRoot.endsWith(QLatin1Char('/')) ? canonicalRoot
                                                                    : canonicalRoot + QLatin1Char('/');
    return target.startsWith(prefix);
}

void collect(const QString &dir, const QString &canonicalRoot, QStringList *files,
             const std::atomic<bool> *cancel, int limit)
{
    const QFileInfoList entries = QDir(dir).entryInfoList(
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name);
    for (const QFileInfo &fi : entries) {
        if ((cancel && cancel->load()) || (limit >= 0 && files->size() >= limit))
            return;
        if (fi.isDir()) {
            // Lien vers un dossier : pas suivi (boucles, doublons).
            if (!fi.isSymLink() && !FileSearch::ignoredNames().contains(fi.fileName()))
                collect(fi.filePath(), canonicalRoot, files, cancel, limit);
        } else if (fi.isFile() && (!fi.isSymLink() || linksInside(fi, canonicalRoot))) {
            *files << fi.filePath();
        }
    }
}

bool isLineBreak(QChar c)
{
    return c == QLatin1Char('\n') || c == QLatin1Char('\r');
}

} // namespace

FileSearch::FileSearch(QObject *parent)
    : QObject(parent)
{
}

FileSearch::~FileSearch()
{
    cancel();
}

const QStringList &FileSearch::ignoredNames()
{
    static const QStringList names = {
        QStringLiteral(".git"),         QStringLiteral(".hg"),           QStringLiteral(".svn"),
        QStringLiteral("node_modules"), QStringLiteral("build"),         QStringLiteral("__pycache__"),
        QStringLiteral(".venv"),        QStringLiteral("venv"),          QStringLiteral(".cache"),
        QStringLiteral(".mypy_cache"),  QStringLiteral(".pytest_cache"), QStringLiteral(".idea"),
        QStringLiteral(".inkwell"),   // état du cahier (NotebookSpace)
    };
    return names;
}

QStringList FileSearch::collectFiles(const QString &root, const std::atomic<bool> *cancel, int limit)
{
    QStringList files;
    const QString absolute = QDir(root).absolutePath();
    collect(absolute, QFileInfo(absolute).canonicalFilePath(), &files, cancel, limit);
    return files;
}

bool FileSearch::readText(const QString &path, QString *text, QString *error)
{
    QByteArray bytes;
    return readBytes(path, &bytes, error) && decode(bytes, text, error);
}

QList<SearchHit> FileSearch::hitsIn(const QString &text, const SearchPattern &pattern, int limit)
{
    QList<SearchHit> hits;
    int line = 0;
    qsizetype pos = 0;         // position atteinte dans le parcours des lignes
    qsizetype lineStart = 0;
    qsizetype lineEnd = -1;    // fin de la ligne courante, calculée à la demande
    QString lineText;          // partagé par ses occurrences : une ligne peut être énorme (fichier minifié)
    for (const SearchPattern::Occurrence &o : pattern.findAll(text, limit)) {
        // Lignes passées jusqu'au début de l'occurrence (\n, \r\n ou \r seul).
        for (; pos < o.start; ++pos) {
            const QChar c = text.at(pos);
            if (c == QLatin1Char('\r') && pos + 1 < text.size() && text.at(pos + 1) == QLatin1Char('\n'))
                continue;   // le \n qui suit compte pour les deux
            if (isLineBreak(c)) {
                ++line;
                lineStart = pos + 1;
                lineEnd = -1;
            }
        }
        if (lineEnd < 0) {
            lineEnd = lineStart;
            while (lineEnd < text.size() && !isLineBreak(text.at(lineEnd)))
                ++lineEnd;
            lineText = text.mid(lineStart, lineEnd - lineStart);
        }
        SearchHit hit;
        hit.line = line;
        hit.column = o.start - lineStart;
        hit.length = std::max<qsizetype>(0, std::min(o.length, lineEnd - o.start));
        hit.lineText = lineText;
        hit.captures = o.captures;
        hits << hit;
    }
    return hits;
}

FileSearch::Summary FileSearch::run(const Request &request, const std::atomic<bool> &cancel,
                                    const std::function<void(const FileHits &)> &onFile)
{
    Summary summary;
    const SearchPattern pattern(request.options);
    if (!pattern.isValid())
        return summary;
    const QDir root(request.root);
    for (const QString &path : collectFiles(request.root, &cancel)) {
        if (cancel.load()) {
            summary.cancelled = true;
            break;
        }
        // Lien (forcément vers un fichier du projet) : sa cible est cherchée pour elle-même ;
        // le compter en double fausserait « Tout remplacer », qui n'écrit pas à travers.
        const QFileInfo info(path);
        if (info.isSymLink()
            || std::any_of(request.skippedSuffixes.cbegin(), request.skippedSuffixes.cend(),
                           [&path](const QString &s) { return path.endsWith(s, Qt::CaseInsensitive); }))
            continue;
        QString text;
        const QString canonical = info.canonicalFilePath();
        if (request.openTexts.contains(canonical))
            text = request.openTexts.value(canonical);
        else if (!readText(path, &text))
            continue;
        ++summary.filesSearched;
        const QList<SearchHit> hits = hitsIn(text, pattern, HitLimit - summary.hits);
        if (hits.isEmpty())
            continue;
        ++summary.filesMatched;
        summary.hits += static_cast<int>(hits.size());
        onFile(FileHits{path, root.relativeFilePath(path), hits});
        if (summary.hits >= HitLimit) {
            summary.truncated = true;
            break;
        }
    }
    if (cancel.load())
        summary.cancelled = true;
    return summary;
}

void FileSearch::start(const Request &request)
{
    cancel();
    m_cancel = false;
    const int generation = ++m_generation;
    // Résultats renvoyés au fil principal ; ceux d'une recherche remplacée sont ignorés.
    auto deliver = [this, generation](std::function<void()> fn) {
        QMetaObject::invokeMethod(
            this, [this, generation, fn] {
                if (generation == m_generation)
                    fn();
            },
            Qt::QueuedConnection);
    };
    m_thread.reset(QThread::create([this, request, deliver] {
        const Summary summary = run(request, m_cancel, [this, &deliver](const FileHits &hits) {
            deliver([this, hits] { Q_EMIT fileFound(hits); });
        });
        deliver([this, summary] { Q_EMIT finished(summary); });
    }));
    m_thread->start(QThread::LowPriority);
}

void FileSearch::cancel()
{
    if (!m_thread)
        return;
    m_cancel = true;
    m_thread->wait();
    m_thread.reset();
    ++m_generation;
}

bool FileSearch::isRunning() const
{
    return m_thread && m_thread->isRunning();
}

int FileSearch::replaceInFile(const QString &path, const SearchPattern &pattern, const QString &replacement,
                              QString *error)
{
    // Lien : le fichier cible est remplacé pour lui-même s'il est dans le projet ; écrire
    // à travers le lien le traiterait deux fois, ou toucherait un fichier hors du projet.
    if (QFileInfo(path).isSymLink()) {
        if (error)
            *error = QObject::tr("lien symbolique, laissé tel quel");
        return -1;
    }
    QByteArray bytes;
    QString text;
    if (!readBytes(path, &bytes, error) || !decode(bytes, &text, error))
        return -1;
    int count = 0;
    const QString replaced = pattern.replaceAll(text, replacement, &count);
    if (count == 0)
        return 0;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return -1;
    }
    // BOM d'origine gardé. Disque plein : write peut n'écrire qu'une partie sans signaler
    // d'erreur ; sans ce contrôle, commit remplacerait le fichier par un texte tronqué.
    const QByteArray out = (bytes.startsWith(utf8Bom) ? utf8Bom : QByteArray()) + replaced.toUtf8();
    const bool complete = file.write(out) == out.size();
    if (!complete || !file.commit()) {
        if (error)
            *error = complete ? file.errorString() : QObject::tr("écriture incomplète (disque plein ?)");
        return -1;
    }
    return count;
}
