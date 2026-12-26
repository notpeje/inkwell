#include "app/SessionStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

SessionStore::SessionStore(const QString &stateDir)
    : m_path(stateDir + QStringLiteral("/sessions.json"))
{
}

QString SessionStore::defaultStateDir()
{
    // QStandardPaths ne connaît ce dossier qu'à partir de Qt 6.7.
    const QString base = qEnvironmentVariable("XDG_STATE_HOME");
    return (QDir::isAbsolutePath(base) ? base : QDir::homePath() + QStringLiteral("/.local/state"))
           + QStringLiteral("/inkwell");
}

QList<SessionStore::Session> SessionStore::load() const
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QList<Session> sessions;
    const QJsonArray array = QJsonDocument::fromJson(file.readAll()).object().value(QLatin1String("sessions")).toArray();
    for (const QJsonValue &value : array) {
        const QJsonObject o = value.toObject();
        Session s;
        s.project = o.value(QLatin1String("project")).toString();
        s.current = o.value(QLatin1String("current")).toInt(-1);
        s.other = o.value(QLatin1String("other")).toInt(-1);
        for (const QJsonValue &f : o.value(QLatin1String("files")).toArray()) {
            const QJsonObject fo = f.toObject();
            s.files << File{fo.value(QLatin1String("path")).toString(), fo.value(QLatin1String("line")).toInt(),
                            fo.value(QLatin1String("column")).toInt(), fo.value(QLatin1String("right")).toBool()};
        }
        sessions << s;
    }
    return sessions;
}

SessionStore::Session SessionStore::session(const QString &project) const
{
    for (const Session &s : load()) {
        if (s.project == project)
            return s;
    }
    Session none;
    none.project = project;
    return none;
}

SessionStore::Session SessionStore::last() const
{
    const QList<Session> sessions = load();
    return sessions.isEmpty() ? Session{} : sessions.first();
}

bool SessionStore::save(const Session &session) const
{
    QList<Session> sessions = load();
    sessions.removeIf([&session](const Session &s) { return s.project == session.project; });
    sessions.prepend(session);
    if (sessions.size() > MaxProjects)
        sessions.resize(MaxProjects);

    QJsonArray array;
    for (const Session &s : std::as_const(sessions)) {
        QJsonArray files;
        for (const File &f : s.files) {
            QJsonObject file{{QStringLiteral("path"), f.path}, {QStringLiteral("line"), f.line},
                             {QStringLiteral("column"), f.column}};
            if (f.right)
                file.insert(QStringLiteral("right"), true);
            files << file;
        }
        QJsonObject o{{QStringLiteral("project"), s.project}, {QStringLiteral("files"), files},
                      {QStringLiteral("current"), s.current}};
        if (s.other >= 0)
            o.insert(QStringLiteral("other"), s.other);
        array << o;
    }
    if (!QDir().mkpath(QFileInfo(m_path).absolutePath()))
        return false;
    const QByteArray data = QJsonDocument(QJsonObject{{QStringLiteral("sessions"), array}}).toJson();
    QSaveFile file(m_path);
    return file.open(QIODevice::WriteOnly) && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
           && file.write(data) == data.size() && file.commit();
}
