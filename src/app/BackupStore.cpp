#include "app/BackupStore.h"

#include "editor/EditorTab.h"
#include "editor/EditorColumns.h"
#include "project/FileWatcher.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QTimer>
#include <QUuid>

namespace {

constexpr auto OwnerOnly = QFile::ReadOwner | QFile::WriteOwner;

std::unique_ptr<QLockFile> lockFor(const QString &dir)
{
    auto lock = std::make_unique<QLockFile>(dir + QStringLiteral("/lock"));
    // Périmé seulement si son processus est mort, jamais à l'ancienneté.
    lock->setStaleLockTime(0);
    return lock;
}

} // namespace

BackupStore::BackupStore(const QString &stateDir, EditorColumns *columns, QObject *parent, const QString &onlyIn)
    : QObject(parent)
    , m_root(stateDir + QStringLiteral("/backups"))
    , m_onlyIn(onlyIn)
    , m_columns(columns)
    , m_timer(new QTimer(this))
{
    m_timer->setSingleShot(true);
    m_timer->setInterval(Delay);
    connect(m_timer, &QTimer::timeout, this, &BackupStore::flush);
    connect(columns, &EditorColumns::editorOpened, this, &BackupStore::track);
    for (EditorTab *e : columns->editors())
        track(e);
}

// Verrous rendus : des copies réservées et ni restaurées ni jetées seront reproposées.
BackupStore::~BackupStore() = default;

void BackupStore::track(EditorTab *editor)
{
    auto changed = [this, editor] {
        if (m_finished)
            return;
        m_dirty.insert(editor);
        // Pas relancé à chaque frappe : une frappe continue ne repousse pas la copie.
        if (!m_timer->isActive())
            m_timer->start();
    };
    connect(editor, &QsciScintilla::textChanged, this, changed);
    connect(editor, &QsciScintilla::modificationChanged, this, changed);
    connect(editor, &EditorTab::filePathChanged, this, changed);
    connect(editor, &QObject::destroyed, this, [this, editor] {
        m_dirty.remove(editor);
        const QString file = m_files.take(editor);
        if (!file.isEmpty())
            QFile::remove(file);
    });
}

QByteArray BackupStore::hashOf(const QString &path)
{
    QFile file(path);
    if (path.isEmpty() || !QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly))
        return {};
    return FileWatcher::fingerprint(file.readAll());
}

bool BackupStore::isAllowed(const QString &path) const
{
    if (m_onlyIn.isEmpty())
        return true;
    if (!QDir::isAbsolutePath(path))
        return false;
    // Première partie qui existe, liens suivis ; un lien cassé mène on ne sait où.
    QString existing = QDir::cleanPath(path);
    while (!QFileInfo::exists(existing) && !QFileInfo(existing).isSymLink())
        existing = QFileInfo(existing).path();
    const QString root = QFileInfo(m_onlyIn).canonicalFilePath();
    const QString real = QFileInfo(existing).canonicalFilePath();
    return !root.isEmpty() && (real == root || real.startsWith(root + QLatin1Char('/')));
}

bool BackupStore::ensureDir()
{
    if (!m_dir.isEmpty())
        return true;
    const QString dir = m_root + QLatin1Char('/') + QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (!QDir().mkpath(m_root) || !QDir().mkdir(dir, OwnerOnly | QFile::ExeOwner))
        return false;
    m_lock = lockFor(dir);
    if (!m_lock->tryLock(0))
        return false;
    m_dir = dir;
    return true;
}

bool BackupStore::write(const QString &file, const EditorTab *editor) const
{
    // Fichier déjà en conflit avec le disque : empreinte vide, le conflit sera resignalé.
    const bool conflict = editor->diskState() == EditorTab::DiskState::Changed;
    const QJsonObject object{
        {QStringLiteral("path"), editor->filePath()},
        {QStringLiteral("encoding"), TextEncoding::key(editor->encoding())},
        {QStringLiteral("disk"), conflict ? QString() : QString::fromLatin1(hashOf(editor->filePath()).toHex())},
        {QStringLiteral("text"), editor->text()}};
    const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Compact);
    QSaveFile out(file);   // disque plein : write peut n'écrire qu'une partie
    return out.open(QIODevice::WriteOnly) && out.setPermissions(OwnerOnly) && out.write(data) == data.size()
           && out.commit();
}

bool BackupStore::read(const QString &file, Backup *backup)
{
    QFile in(file);
    if (!in.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(in.readAll());
    if (!doc.isObject() || !doc.object().value(QLatin1String("text")).isString())
        return false;
    const QJsonObject o = doc.object();
    backup->path = o.value(QLatin1String("path")).toString();
    backup->text = o.value(QLatin1String("text")).toString();
    backup->encoding = TextEncoding::fromKey(o.value(QLatin1String("encoding")).toString());
    backup->diskHash = QByteArray::fromHex(o.value(QLatin1String("disk")).toString().toLatin1());
    return true;
}

void BackupStore::flush()
{
    m_timer->stop();
    if (m_finished)
        return;
    const QSet<EditorTab *> dirty = std::exchange(m_dirty, {});
    for (EditorTab *editor : dirty) {
        const bool wanted = editor->isModified() && editor->length() <= MaxTextSize;
        if (!wanted) {
            const QString file = m_files.take(editor);
            if (!file.isEmpty())
                QFile::remove(file);
            continue;
        }
        if (!ensureDir())
            return;
        QString &file = m_files[editor];
        if (file.isEmpty())
            file = m_dir + QStringLiteral("/%1.json").arg(m_next++);
        // Disque plein… : nouvel essai à la prochaine frappe ; la copie d'avant, entière, reste.
        if (!write(file, editor) && !QFile::exists(file))
            m_files.remove(editor);
    }
}

void BackupStore::finish()
{
    m_finished = true;
    m_timer->stop();
    m_dirty.clear();
    m_files.clear();
    if (m_dir.isEmpty())
        return;
    m_lock.reset();
    QDir(m_dir).removeRecursively();
    m_dir.clear();
}

const QList<BackupStore::Backup> &BackupStore::findOrphans()
{
    const QDir root(m_root);
    for (const QString &name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
        const QString dir = root.filePath(name);
        if (dir == m_dir)
            continue;
        std::unique_ptr<QLockFile> lock = lockFor(dir);
        if (!lock->tryLock(0))
            continue;   // fenêtre vivante
        QList<Backup> found;
        bool unreadable = false;
        for (const QString &file : QDir(dir).entryList({QStringLiteral("*.json")}, QDir::Files)) {
            Backup backup;
            if (!read(QDir(dir).filePath(file), &backup)) {
                unreadable = true;
                continue;
            }
            if (!isAllowed(backup.path))
                backup.path.clear();
            // Enregistré juste avant l'arrêt : rien à récupérer.
            const std::optional<QByteArray> bytes = TextEncoding::encode(backup.text, backup.encoding);
            if (!backup.path.isEmpty() && bytes && FileWatcher::fingerprint(*bytes) == hashOf(backup.path))
                continue;
            found << backup;
        }
        if (found.isEmpty()) {
            // Une copie illisible n'est pas effacée : elle peut encore servir à la main.
            lock.reset();
            if (!unreadable)
                QDir(dir).removeRecursively();
            continue;
        }
        m_orphans << found;
        m_orphanDirs.push_back({dir, std::move(lock)});
    }
    return m_orphans;
}

int BackupStore::restoreOrphans()
{
    const QList<Backup> backups = m_orphans;
    for (const Backup &b : backups) {
        const QByteArray disk = hashOf(b.path);
        EditorTab *editor = m_columns->openRecovered(b.path, b.text, b.encoding);
        // Le fichier a changé depuis la copie : le bandeau habituel laisse choisir.
        if (!editor->isUntitled() && !disk.isEmpty() && disk != b.diskHash)
            editor->setDiskState(EditorTab::DiskState::Changed);
        m_dirty.insert(editor);
    }
    // Recopiées dans le dossier de cette fenêtre avant d'effacer les anciennes.
    flush();
    if (m_files.size() >= backups.size() || backups.isEmpty())
        discardOrphans();
    return static_cast<int>(backups.size());
}

void BackupStore::discardOrphans()
{
    m_orphans.clear();
    for (Orphan &orphan : m_orphanDirs) {
        orphan.lock.reset();
        QDir(orphan.dir).removeRecursively();
    }
    m_orphanDirs.clear();
}
