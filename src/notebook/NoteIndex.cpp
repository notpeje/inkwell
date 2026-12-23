#include "notebook/NoteIndex.h"

#include "project/FileSearch.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QThread>

#include <algorithm>

namespace {

constexpr int CacheVersion = 2;

bool isNote(const QString &path)
{
    return path.endsWith(QLatin1String(".md"), Qt::CaseInsensitive);
}

QString fileName(const QString &path)
{
    return path.mid(path.lastIndexOf(QLatin1Char('/')) + 1);
}

QString folder(const QString &path)
{
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    return slash < 0 ? QString() : path.left(slash);
}

QString withoutNoteSuffix(const QString &path)
{
    return isNote(path) ? path.chopped(3) : path;
}

} // namespace

NoteIndex::NoteIndex(const QString &root, const QString &cachePath, const QString &skippedFolder, QObject *parent)
    : QObject(parent)
    , m_root(root)
    , m_cachePath(cachePath)
    , m_skipped(skippedFolder + QLatin1Char('/'))
{
}

NoteIndex::~NoteIndex()
{
    stop();
}

// --- Parcours -------------------------------------------------------------------

bool NoteIndex::readNote(const QString &path, Note *note)
{
    const QFileInfo info(path);
    note->modified = info.lastModified().toMSecsSinceEpoch();
    note->size = info.size();
    QString text;
    if (!FileSearch::readText(path, &text))
        return false;
    note->content = WikiLinks::read(text);
    return true;
}

NoteIndex::Scan NoteIndex::scan(const QString &root, const QString &skipped, const Notes &known,
                                const std::atomic<bool> *cancel)
{
    Scan result;
    const QString prefix = root + QLatin1Char('/');
    for (const QString &path : FileSearch::collectFiles(root, cancel)) {
        if (cancel && cancel->load())
            return {};
        const QString file = path.startsWith(prefix) ? path.mid(prefix.size()) : QDir(root).relativeFilePath(path);
        if (file.startsWith(skipped) || file.startsWith(QLatin1Char('.')) || file.contains(QLatin1String("/.")))
            continue;
        result.files << file;
        if (!isNote(file))
            continue;
        const QFileInfo info(path);
        const auto old = known.constFind(file);
        if (old != known.cend() && old->size == info.size() && old->modified == info.lastModified().toMSecsSinceEpoch()) {
            result.notes.insert(file, *old);
            continue;
        }
        Note note;
        readNote(path, &note);   // illisible : gardée sans contenu
        result.notes.insert(file, note);
    }
    return result;
}

void NoteIndex::refresh()
{
    if (m_thread && m_thread->isRunning()) {
        m_again = true;
        return;
    }
    if (m_thread)
        m_thread->wait();
    m_again = false;
    m_cancel = false;
    const int generation = ++m_generation;
    m_thread.reset(QThread::create([this, generation, root = m_root, skipped = m_skipped, cache = m_cachePath,
                                    known = m_notes, first = !m_ready] {
        const Notes before = first ? readCache(cache) : known;
        Scan result = scan(root, skipped, before, &m_cancel);
        if (m_cancel.load())
            return;
        writeCache(cache, result.notes);
        QMetaObject::invokeMethod(
            this, [this, generation, result = std::move(result)]() mutable {
                if (generation != m_generation)
                    return;
                if (m_again) {   // changé pendant le parcours : résultat peut-être périmé
                    m_thread->wait();
                    refresh();
                    if (m_ready)
                        return;
                    m_again = true;
                }
                take(std::move(result));
            },
            Qt::QueuedConnection);
    }));
    m_thread->start(QThread::LowPriority);
}

void NoteIndex::stop()
{
    ++m_generation;
    if (!m_thread)
        return;
    m_cancel = true;
    m_thread->wait();
    m_thread.reset();
}

void NoteIndex::ensureReady()
{
    if (m_ready)
        return;
    stop();
    take(scan(m_root, m_skipped, readCache(m_cachePath), nullptr));
}

void NoteIndex::take(Scan scan)
{
    m_notes = std::move(scan.notes);
    m_files = std::move(scan.files);
    rebuildNames();
    m_ready = true;
    Q_EMIT updated();
}

void NoteIndex::updateFile(const QString &path)
{
    const QString file = relative(path);
    if (file.isEmpty() || isSkipped(file))
        return;
    if (m_thread && m_thread->isRunning())
        m_again = true;
    if (!m_ready)
        return;
    const bool added = !m_byPath.contains(key(file));
    if (added) {
        m_files << file;
        addName(file);
    }
    if (isNote(file)) {
        Note note;
        readNote(path, &note);
        m_notes.insert(file, note);
    }
    if (added)
        Q_EMIT updated();
    else
        Q_EMIT noteChanged(file);
}

bool NoteIndex::isSkipped(const QString &relative) const
{
    return relative.startsWith(m_skipped) || relative.startsWith(QLatin1Char('.'))
           || relative.contains(QLatin1String("/."));
}

// --- Cache ----------------------------------------------------------------------

NoteIndex::Notes NoteIndex::readCache(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.value(QLatin1String("version")).toInt() != CacheVersion)
        return {};
    Notes notes;
    const QJsonObject list = root.value(QLatin1String("notes")).toObject();
    for (auto it = list.begin(); it != list.end(); ++it) {
        const QJsonObject o = it->toObject();
        Note note;
        note.modified = static_cast<qint64>(o.value(QLatin1String("m")).toDouble());
        note.size = static_cast<qint64>(o.value(QLatin1String("s")).toDouble(-1));
        for (const QJsonValue v : o.value(QLatin1String("l")).toArray())
            note.content.targets << v.toString();
        for (const QJsonValue v : o.value(QLatin1String("t")).toArray())
            note.content.tags << v.toString();
        for (const QJsonValue v : o.value(QLatin1String("p")).toArray())
            note.content.properties << std::pair{v.toArray().at(0).toString(), v.toArray().at(1).toString()};
        notes.insert(it.key(), note);
    }
    return notes;
}

void NoteIndex::writeCache(const QString &path, const Notes &notes)
{
    QJsonObject list;
    for (auto it = notes.cbegin(); it != notes.cend(); ++it) {
        QJsonArray properties;
        for (const auto &[name, value] : it->content.properties)
            properties << QJsonArray{name, value};
        list.insert(it.key(), QJsonObject{{QStringLiteral("m"), double(it->modified)},
                                          {QStringLiteral("s"), double(it->size)},
                                          {QStringLiteral("l"), QJsonArray::fromStringList(it->content.targets)},
                                          {QStringLiteral("t"), QJsonArray::fromStringList(it->content.tags)},
                                          {QStringLiteral("p"), properties}});
    }
    const QByteArray data = QJsonDocument(QJsonObject{{QStringLiteral("version"), CacheVersion},
                                                      {QStringLiteral("notes"), list}})
                                .toJson(QJsonDocument::Compact);
    QFile old(path);
    if (old.open(QIODevice::ReadOnly) && old.readAll() == data)
        return;
    QSaveFile file(path);   // perdu ou illisible : simplement refait
    if (file.open(QIODevice::WriteOnly)) {
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
        if (file.write(data) == data.size())
            file.commit();
    }
}

// --- Noms et liens --------------------------------------------------------------

QString NoteIndex::key(const QString &text)
{
    return text.normalized(QString::NormalizationForm_C).toCaseFolded();
}

void NoteIndex::addName(const QString &file)
{
    m_byPath.insert(key(file), file);
    m_byName[key(fileName(file))] << file;
}

void NoteIndex::rebuildNames()
{
    m_byPath.clear();
    m_byName.clear();
    for (const QString &file : std::as_const(m_files))
        addName(file);
}

QString NoteIndex::relative(const QString &path) const
{
    return path.startsWith(m_root + QLatin1Char('/')) ? path.mid(m_root.size() + 1) : QString();
}

QString NoteIndex::absolute(const QString &relative) const
{
    return m_root + QLatin1Char('/') + relative;
}

QStringList NoteIndex::tags() const
{
    QMap<QString, QString> tags;
    for (const Note &note : m_notes)
        for (const QString &tag : note.content.tags)
            if (!tags.contains(key(tag)))
                tags.insert(key(tag), tag);
    return tags.values();
}

QString NoteIndex::resolve(const QString &target, const QString &from) const
{
    if (target.isEmpty())
        return {};
    const bool rooted = target.startsWith(QLatin1Char('/'));
    const QString wanted = key(rooted ? target.mid(1) : target);
    for (const QString &candidate : QStringList{wanted + QStringLiteral(".md"), wanted}) {
        if (rooted || wanted.contains(QLatin1Char('/'))) {
            if (const QString file = m_byPath.value(candidate); !file.isEmpty())
                return file;
            if (rooted)
                continue;
        }
        QStringList files = m_byName.value(key(fileName(candidate)));
        if (wanted.contains(QLatin1Char('/')))   // fin de chemin : [[Amis/Paul]]
            files.removeIf([&](const QString &f) { return !key(f).endsWith(QLatin1Char('/') + candidate); });
        if (files.isEmpty())
            continue;
        const QString here = folder(from);
        return *std::min_element(files.cbegin(), files.cend(), [&here](const QString &a, const QString &b) {
            const bool nearA = folder(a) == here, nearB = folder(b) == here;
            if (nearA != nearB)
                return nearA;
            const qsizetype depthA = a.count(QLatin1Char('/')), depthB = b.count(QLatin1Char('/'));
            return depthA != depthB ? depthA < depthB : a < b;
        });
    }
    return {};
}

QString NoteIndex::linkText(const QString &file) const
{
    const QString path = withoutNoteSuffix(file);
    if (m_byName.value(key(fileName(file))).size() <= 1)
        return fileName(path);
    // À la racine, le nom seul pourrait désigner un voisin : « / » part de la racine.
    return path.contains(QLatin1Char('/')) ? path : QLatin1Char('/') + path;
}

QStringList NoteIndex::backlinks(const QString &file) const
{
    QStringList result;
    for (auto it = m_notes.cbegin(); it != m_notes.cend(); ++it) {
        const QStringList &targets = it->content.targets;
        if (std::any_of(targets.cbegin(), targets.cend(), [&](const QString &t) { return resolve(t, it.key()) == file; }))
            result << it.key();
    }
    return result;
}

QList<NoteIndex::Change> NoteIndex::rename(const QString &from, const QString &to)
{
    const auto moved = [&](const QString &file) {
        return file == from || file.startsWith(from + QLatin1Char('/')) ? to + file.mid(from.size()) : file;
    };
    if (m_thread && m_thread->isRunning())
        m_again = true;
    // Où mène chaque lien avant.
    QHash<QString, QHash<QString, QString>> before;
    for (auto it = m_notes.cbegin(); it != m_notes.cend(); ++it)
        for (const QString &target : it->content.targets)
            if (const QString file = resolve(target, it.key()); !file.isEmpty())
                before[moved(it.key())].insert(target, moved(file));

    Notes notes;
    for (auto it = m_notes.cbegin(); it != m_notes.cend(); ++it)
        if (const QString file = moved(it.key()); isNote(file) && !isSkipped(file))
            notes.insert(file, *it);
    m_notes = notes;
    QStringList files;
    for (const QString &file : std::as_const(m_files))
        if (const QString name = moved(file); !isSkipped(name))
            files << name;
    m_files = files;
    rebuildNames();

    QList<Change> changes;
    for (auto it = before.cbegin(); it != before.cend(); ++it) {
        Change change{it.key(), {}};
        for (auto link = it->cbegin(); link != it->cend(); ++link)
            if (m_byPath.contains(key(link.value())) && resolve(link.key(), it.key()) != link.value())
                change.targets.insert(link.key(), linkText(link.value()));
        if (!change.targets.isEmpty() && m_notes.contains(change.note))
            changes << change;
    }
    Q_EMIT updated();
    return changes;
}
