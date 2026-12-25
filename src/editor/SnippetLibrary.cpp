#include "editor/SnippetLibrary.h"

#include "config/JsonText.h"
#include "editor/LexerFactory.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSaveFile>

// Ressources d'une bibliothèque statique : à enregistrer explicitement (hors espace de noms).
static void initSnippetResources()
{
    static const bool done = [] {
        Q_INIT_RESOURCE(snippets);
        return true;
    }();
    Q_UNUSED(done);
}

namespace {

bool isWordChar(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

} // namespace

SnippetLibrary::SnippetLibrary(const QString &userPath)
    : m_userPath(userPath)
{
    initSnippetResources();
}

QString SnippetLibrary::pathNextTo(const QString &configPath)
{
    return QFileInfo(configPath).absoluteDir().filePath(QStringLiteral("snippets.json"));
}

QStringList SnippetLibrary::builtinLanguages()
{
    initSnippetResources();
    QStringList list;
    const QStringList files = QDir(QStringLiteral(":/snippets")).entryList({QStringLiteral("*.json")}, QDir::Files);
    for (const QString &f : files)
        list << QFileInfo(f).completeBaseName();
    return list;
}

QString SnippetLibrary::key(const QString &language)
{
    return language.isEmpty() ? QStringLiteral("text") : language;
}

QList<SnippetLibrary::Entry> SnippetLibrary::parseEntries(const QJsonObject &object, const QString &where,
                                                          bool user, QStringList *warnings)
{
    QList<Entry> list;
    for (auto it = object.begin(); it != object.end(); ++it) {
        const QString what = where + QStringLiteral(" / ") + it.key();
        if (!it.value().isObject()) {
            if (warnings)
                *warnings << QObject::tr("%1 : objet { \"prefix\", \"body\" } attendu").arg(what);
            continue;
        }
        const QJsonObject o = it.value().toObject();
        Entry e;
        e.name = it.key();
        e.prefix = o.value(QLatin1String("prefix")).toString().trimmed();
        e.description = o.value(QLatin1String("description")).toString();
        e.user = user;
        const QJsonValue body = o.value(QLatin1String("body"));
        if (body.isString()) {
            e.body = body.toString();
        } else if (body.isArray()) {
            QStringList lines;
            for (const QJsonValue &line : body.toArray())
                lines << line.toString();
            e.body = lines.join(QLatin1Char('\n'));
        }
        if (e.prefix.isEmpty() || e.prefix.contains(QLatin1Char(' ')) || !(body.isString() || body.isArray())) {
            if (warnings)
                *warnings << QObject::tr("%1 : \"prefix\" (sans espace) et \"body\" attendus").arg(what);
            continue;
        }
        list << e;
    }
    return list;
}

const QList<SnippetLibrary::Entry> &SnippetLibrary::builtin(const QString &key) const
{
    auto it = m_builtin.find(key);
    if (it == m_builtin.end()) {
        QList<Entry> list;
        QFile file(QStringLiteral(":/snippets/%1.json").arg(key));
        if (file.open(QIODevice::ReadOnly)) {
            const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            list = parseEntries(doc.object(), key, false, nullptr);
        }
        it = m_builtin.insert(key, list);
    }
    return *it;
}

bool SnippetLibrary::loadUser()
{
    m_lastError.clear();
    if (m_userPath.isEmpty() || !QFileInfo::exists(m_userPath)) {
        m_user.clear();
        m_warnings.clear();
        return true;
    }
    QFile file(m_userPath);
    if (!file.open(QIODevice::ReadOnly)) {
        m_lastError = QObject::tr("%1 : %2").arg(m_userPath, file.errorString());
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(JsonText::stripComments(file.readAll()), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        m_lastError = QObject::tr("%1 : JSON invalide à la position %2 (%3)")
                          .arg(m_userPath)
                          .arg(parseError.offset)
                          .arg(parseError.errorString());
        return false;
    }
    if (!doc.isObject()) {
        m_lastError = QObject::tr("%1 : un objet JSON { … } est attendu").arg(m_userPath);
        return false;
    }

    QStringList warnings;
    QHash<QString, QList<Entry>> user;
    const QJsonObject root = doc.object();
    for (auto it = root.begin(); it != root.end(); ++it) {
        const QString lang = it.key();
        if (lang != QLatin1String("*") && lang != QLatin1String("text") && !LexerFactory::language(lang))
            warnings << QObject::tr("snippets.json : langage inconnu « %1 »").arg(lang);
        if (!it.value().isObject()) {
            warnings << QObject::tr("snippets.json : %1 : objet { … } attendu").arg(lang);
            continue;
        }
        user[lang] << parseEntries(it.value().toObject(), QStringLiteral("snippets.json : ") + lang, true, &warnings);
    }
    m_user = user;
    m_warnings = warnings;
    return true;
}

QList<SnippetLibrary::Entry> SnippetLibrary::snippets(const QString &language) const
{
    const QString k = key(language);
    QMap<QString, Entry> byPrefix;   // trié par préfixe, le dernier ajouté l'emporte
    for (const Entry &e : builtin(k))
        byPrefix.insert(e.prefix, e);
    for (const Entry &e : m_user.value(QStringLiteral("*")))
        byPrefix.insert(e.prefix, e);
    for (const Entry &e : m_user.value(k))
        byPrefix.insert(e.prefix, e);
    return byPrefix.values();
}

std::optional<SnippetLibrary::Entry> SnippetLibrary::matchBefore(const QString &language,
                                                                const QString &textBefore) const
{
    std::optional<Entry> best;
    for (const Entry &e : snippets(language)) {
        if (!textBefore.endsWith(e.prefix) || (best && best->prefix.size() >= e.prefix.size()))
            continue;
        // « if » ne se déclenche pas à la fin de « elif » ; « /** » n'a pas cette contrainte.
        const qsizetype before = textBefore.size() - e.prefix.size() - 1;
        if (isWordChar(e.prefix.front()) && before >= 0 && isWordChar(textBefore.at(before)))
            continue;
        best = e;
    }
    return best;
}

QByteArray SnippetLibrary::userTemplate()
{
    return QObject::tr(
        "// Snippets personnels d'Inkwell. Enregistrer ce fichier dans Inkwell les recharge.\n"
        "// Même forme que les snippets de Pulsar (snippets.cson), en JSON avec commentaires.\n"
        "//\n"
        "// Clés : identifiant du langage (python, bash, c, cpp, java, javascript, html, css,\n"
        "// markdown, json, yaml, sql…), \"text\" pour le texte brut, \"*\" pour tous les langages.\n"
        "// Un snippet de même préfixe qu'un snippet fourni le remplace.\n"
        "//\n"
        "// Dans \"body\" : $1, $2… champs (Tab pour passer au suivant), ${1:défaut} champ avec\n"
        "// texte par défaut, $0 position finale, $1 répété = miroir ; \\n saut de ligne,\n"
        "// \\t un niveau d'indentation ; \\\\$ pour un $ littéral.\n"
        "// Utilisation : taper le préfixe puis Tab, ou le choisir dans la liste de complétion.\n").toUtf8()
        + QByteArrayLiteral(
        "{\n"
        "  // \"python\": {\n"
        "  //   \"main\": {\n"
        "  //     \"prefix\": \"main\",\n"
        "  //     \"body\": \"def main():\\n\\t${1:pass}\\n\\n\\nif __name__ == \\\"__main__\\\":\\n\\tmain()\\n\"\n"
        "  //   }\n"
        "  // }\n"
        "}\n");
}

bool SnippetLibrary::ensureUserFile(QString *error) const
{
    if (m_userPath.isEmpty() || QFileInfo::exists(m_userPath))
        return true;
    if (!QDir().mkpath(QFileInfo(m_userPath).absolutePath())) {
        if (error)
            *error = QObject::tr("Impossible de créer le dossier de %1").arg(m_userPath);
        return false;
    }
    QSaveFile file(m_userPath);
    const QByteArray data = userTemplate();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}
