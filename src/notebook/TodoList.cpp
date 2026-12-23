#include "notebook/TodoList.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSet>
#include <QUuid>

#include <algorithm>

namespace {

const QString TypeKey = QStringLiteral("type");
const QString VersionKey = QStringLiteral("version");
const QString TasksKey = QStringLiteral("tasks");
const QString IdKey = QStringLiteral("id");
const QString TextKey = QStringLiteral("text");
const QString DoneKey = QStringLiteral("done");
const QString CreatedKey = QStringLiteral("created");
const QString DoneAtKey = QStringLiteral("doneAt");
const QString TagKey = QStringLiteral("tag");
const QString Type = QStringLiteral("inkwell-todo");

// Jour seulement : « 2026-12-19 ».
QString now()
{
    return QDate::currentDate().toString(Qt::ISODate);
}

QDate dateOf(const QJsonValue &value)
{
    return QDate::fromString(value.toString().left(10), Qt::ISODate);
}

// Une tâche tient sur une ligne.
QString oneLine(const QString &text)
{
    return text.simplified();
}

} // namespace

TodoList::TodoList(QObject *parent)
    : QObject(parent)
{
    m_root.insert(TypeKey, Type);
    m_root.insert(VersionKey, 1);
}

bool TodoList::fromJson(const QByteArray &json, QString *error)
{
    const auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    QJsonObject root;
    QList<QJsonObject> tasks;
    if (!json.trimmed().isEmpty()) {
        QJsonParseError parse;
        const QJsonDocument doc = QJsonDocument::fromJson(json, &parse);
        if (parse.error != QJsonParseError::NoError)
            return fail(parse.errorString());
        if (!doc.isObject())
            return fail(tr("objet JSON attendu"));
        root = doc.object();
        if (root.value(TypeKey).toString() != Type)
            return fail(tr("« type » n'est pas « %1 »").arg(Type));
        const QJsonValue list = root.take(TasksKey);
        if (!list.isUndefined() && !list.isArray())
            return fail(tr("« tasks » doit être une liste"));
        QSet<QString> ids;
        for (const QJsonValue &value : list.toArray()) {
            if (!value.isObject())
                return fail(tr("tâche qui n'est pas un objet"));
            QJsonObject task = value.toObject();
            // Identifiant manquant ou en double : un neuf, pour que la page s'y retrouve.
            const QString id = task.value(IdKey).toString();
            if (id.isEmpty() || ids.contains(id))
                task.insert(IdKey, QUuid::createUuid().toString(QUuid::Id128).left(12));
            ids.insert(task.value(IdKey).toString());
            tasks << task;
        }
        std::stable_partition(tasks.begin(), tasks.end(),
                              [](const QJsonObject &task) { return !task.value(DoneKey).toBool(); });
    } else {
        root.insert(TypeKey, Type);
        root.insert(VersionKey, 1);
    }
    m_root = root;
    m_tasks = tasks;
    m_undo.clear();
    m_redo.clear();
    Q_EMIT changed();
    return true;
}

QByteArray TodoList::toJson() const
{
    QJsonObject root = m_root;
    QJsonArray tasks;
    for (const QJsonObject &task : m_tasks)
        tasks.append(task);
    root.insert(TasksKey, tasks);
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

int TodoList::pendingCount() const
{
    return int(std::count_if(m_tasks.cbegin(), m_tasks.cend(),
                             [](const QJsonObject &task) { return !task.value(DoneKey).toBool(); }));
}

QString TodoList::id(int index) const
{
    return index >= 0 && index < count() ? m_tasks.at(index).value(IdKey).toString() : QString();
}

QString TodoList::text(int index) const
{
    return index >= 0 && index < count() ? m_tasks.at(index).value(TextKey).toString() : QString();
}

bool TodoList::isDone(int index) const
{
    return index >= 0 && index < count() && m_tasks.at(index).value(DoneKey).toBool();
}

QDate TodoList::created(int index) const
{
    return index >= 0 && index < count() ? dateOf(m_tasks.at(index).value(CreatedKey)) : QDate();
}

QDate TodoList::doneAt(int index) const
{
    return index >= 0 && index < count() ? dateOf(m_tasks.at(index).value(DoneAtKey)) : QDate();
}

namespace {

// Minuscules sans accents : « Élève » → « eleve ».
QString folded(const QString &text)
{
    QString out;
    for (const QChar c : text.normalized(QString::NormalizationForm_D))
        if (c.category() != QChar::Mark_NonSpacing)
            out += c.toCaseFolded();
    return out;
}

} // namespace

bool TodoList::matches(const QString &text, const QString &query)
{
    const QString haystack = folded(text);
    const QStringList words = folded(query).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return std::all_of(words.cbegin(), words.cend(), [&haystack](const QString &word) { return haystack.contains(word); });
}

bool TodoList::overlaps(const QDate &created, const QDate &doneAt, const QDate &from, const QDate &to,
                        const QDate &today)
{
    const QDate end = doneAt.isValid() ? doneAt : today;
    if (to.isValid() && created.isValid() && created > to)
        return false;   // créée après la période
    if (from.isValid() && end.isValid() && end < from)
        return false;   // finie avant la période
    return true;
}

bool TodoList::accepts(int index, const Filter &filter, const QDate &today) const
{
    if (index < 0 || index >= count())
        return false;
    if (filter.byTag && tag(index).compare(filter.tag, Qt::CaseInsensitive) != 0)
        return false;
    if ((filter.from.isValid() || filter.to.isValid())
        && !overlaps(created(index), isDone(index) ? doneAt(index) : QDate(), filter.from, filter.to, today))
        return false;
    return matches(text(index), filter.text);
}

QStringList TodoList::tags() const
{
    QStringList out;
    for (int i = 0; i < count(); ++i) {
        const QString t = tag(i);
        if (!t.isEmpty() && !out.contains(t, Qt::CaseInsensitive))
            out << t;
    }
    out.sort(Qt::CaseInsensitive);
    return out;
}

bool TodoList::hasUntagged() const
{
    for (int i = 0; i < count(); ++i)
        if (tag(i).isEmpty())
            return true;
    return false;
}

int TodoList::indexOf(const QString &id) const
{
    for (int i = 0; i < count(); ++i)
        if (m_tasks.at(i).value(IdKey).toString() == id)
            return i;
    return -1;
}

QSet<QString> TodoList::ids() const
{
    QSet<QString> all;
    all.reserve(m_tasks.size());
    for (const QJsonObject &task : m_tasks)
        all.insert(task.value(IdKey).toString());
    return all;
}

QJsonObject TodoList::newTask(const QString &text, const QString &tag, const QSet<QString> &taken)
{
    QString id;
    do
        id = QUuid::createUuid().toString(QUuid::Id128).left(12);
    while (taken.contains(id));
    QJsonObject task;
    task.insert(IdKey, id);
    task.insert(TextKey, text);
    task.insert(DoneKey, false);
    task.insert(CreatedKey, now());
    task.insert(DoneAtKey, QJsonValue::Null);
    if (!tag.isEmpty())   // absent plutôt que vide : fichier plus court
        task.insert(TagKey, tag);
    return task;
}

QString TodoList::add(const QString &text, const QString &tag)
{
    const QString clean = oneLine(text);
    if (clean.isEmpty())
        return {};
    record();
    const QJsonObject task = newTask(clean, cleanTag(tag), ids());
    m_tasks.insert(pendingCount(), task);
    Q_EMIT changed();
    return task.value(IdKey).toString();
}

QStringList TodoList::addLines(const QString &text)
{
    QStringList lines;
    for (const QString &line : text.split(QLatin1Char('\n'))) {
        // « - [ ] courses » collé depuis une note : sans la case.
        QString clean = oneLine(line);
        static const QStringList prefixes = {QStringLiteral("- [ ] "), QStringLiteral("- [x] "),
                                             QStringLiteral("- "), QStringLiteral("* ")};
        for (const QString &prefix : prefixes)
            if (clean.startsWith(prefix, Qt::CaseInsensitive)) {
                clean = clean.mid(prefix.size()).trimmed();
                break;
            }
        if (!clean.isEmpty())
            lines << clean;
    }
    if (lines.isEmpty())
        return {};
    record();
    QStringList added;
    QSet<QString> taken = ids();
    qsizetype at = pendingCount();
    for (const QString &line : lines) {
        const QJsonObject task = newTask(line, {}, taken);
        m_tasks.insert(at++, task);
        added << task.value(IdKey).toString();
        taken.insert(added.last());
    }
    Q_EMIT changed();
    return added;
}

QString TodoList::tag(int index) const
{
    return index >= 0 && index < count() ? cleanTag(m_tasks.at(index).value(TagKey).toString()) : QString();
}

QString TodoList::cleanTag(const QString &tag)
{
    QString out;
    for (const QChar c : tag)
        if (!c.isSpace())
            out += c;
    return out.left(TagLength);
}

void TodoList::setTag(int index, const QString &tag)
{
    const QString clean = cleanTag(tag);
    if (index < 0 || index >= count() || clean == this->tag(index))
        return;
    record();
    if (clean.isEmpty())
        m_tasks[index].remove(TagKey);
    else
        m_tasks[index].insert(TagKey, clean);
    Q_EMIT changed();
}

void TodoList::update(int index, const QString &text, const QString &tag)
{
    if (index < 0 || index >= count())
        return;
    QString clean = oneLine(text);
    if (clean.isEmpty())
        clean = this->text(index);
    const QString cleanedTag = cleanTag(tag);
    if (clean == this->text(index) && cleanedTag == this->tag(index))
        return;
    record();
    m_tasks[index].insert(TextKey, clean);
    if (cleanedTag.isEmpty())
        m_tasks[index].remove(TagKey);
    else
        m_tasks[index].insert(TagKey, cleanedTag);
    Q_EMIT changed();
}

void TodoList::setText(int index, const QString &text)
{
    const QString clean = oneLine(text);
    if (index < 0 || index >= count() || clean.isEmpty() || clean == this->text(index))
        return;
    record();
    m_tasks[index].insert(TextKey, clean);
    Q_EMIT changed();
}

void TodoList::setDone(int index, bool done)
{
    if (index < 0 || index >= count() || isDone(index) == done)
        return;
    record();
    QJsonObject task = m_tasks.takeAt(index);
    task.insert(DoneKey, done);
    task.insert(DoneAtKey, done ? QJsonValue(now()) : QJsonValue(QJsonValue::Null));
    if (done)
        m_tasks.append(task);
    else
        m_tasks.insert(pendingCount(), task);
    Q_EMIT changed();
}

void TodoList::remove(const QStringList &ids)
{
    const QSet<QString> gone(ids.cbegin(), ids.cend());
    const auto doomed = [&gone](const QJsonObject &task) { return gone.contains(task.value(IdKey).toString()); };
    if (std::none_of(m_tasks.cbegin(), m_tasks.cend(), doomed))
        return;
    record();
    m_tasks.removeIf(doomed);
    Q_EMIT changed();
}

void TodoList::removeDone()
{
    if (pendingCount() == count())
        return;
    record();
    m_tasks.resize(pendingCount());
    Q_EMIT changed();
}

void TodoList::move(int from, int to)
{
    if (from < 0 || from >= count() || to < 0 || to >= count() || from == to || isDone(from) != isDone(to))
        return;
    record();
    m_tasks.move(from, to);
    Q_EMIT changed();
}

void TodoList::reorderPending(const QStringList &ids)
{
    const int pending = pendingCount();
    QHash<QString, int> places;   // tâches pas encore rangées
    places.reserve(pending);
    for (int i = 0; i < pending; ++i)
        places.insert(m_tasks.at(i).value(IdKey).toString(), i);
    QList<int> order;
    order.reserve(pending);
    for (const QString &id : ids) {
        if (const auto it = places.constFind(id); it != places.cend()) {
            order << *it;
            places.erase(it);
        }
    }
    QList<int> others = places.values();
    std::sort(others.begin(), others.end());
    order << others;
    if (std::is_sorted(order.cbegin(), order.cend()))
        return;
    record();
    const QList<QJsonObject> before = m_tasks;
    for (int i = 0; i < pending; ++i)
        m_tasks[i] = before.at(order.at(i));
    Q_EMIT changed();
}

void TodoList::record()
{
    m_undo << State{m_root, m_tasks};
    if (m_undo.size() > UndoLimit)
        m_undo.removeFirst();
    m_redo.clear();
}

void TodoList::restore(const State &state)
{
    m_root = state.root;
    m_tasks = state.tasks;
    Q_EMIT changed();
}

void TodoList::undo()
{
    if (m_undo.isEmpty())
        return;
    m_redo << State{m_root, m_tasks};
    restore(m_undo.takeLast());
}

void TodoList::redo()
{
    if (m_redo.isEmpty())
        return;
    m_undo << State{m_root, m_tasks};
    restore(m_redo.takeLast());
}
