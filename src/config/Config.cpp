#include "config/Config.h"

#include "config/ConfigTemplate.h"
#include "config/JsonText.h"
#include "editor/ThemeCatalog.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

// Lecture d'une clé avec repli sur la valeur courante (le défaut) si le type ne va pas.
void readBool(const QJsonObject &obj, const QString &section, const char *key, bool &out,
              QStringList &warnings)
{
    const QJsonValue v = obj.value(QLatin1String(key));
    if (v.isUndefined())
        return;
    if (v.isBool())
        out = v.toBool();
    else
        warnings << QObject::tr("%1.%2 : booléen attendu (true ou false)").arg(section, QLatin1String(key));
}

void readInt(const QJsonObject &obj, const QString &section, const char *key, int min, int max,
             int &out, QStringList &warnings)
{
    const QJsonValue v = obj.value(QLatin1String(key));
    if (v.isUndefined())
        return;
    const double d = v.toDouble(-1e9);
    if (!v.isDouble() || d != static_cast<int>(d) || d < min || d > max) {
        warnings << QObject::tr("%1.%2 : entier de %3 à %4 attendu")
                        .arg(section, QLatin1String(key)).arg(min).arg(max);
        return;
    }
    out = static_cast<int>(d);
}

void readString(const QJsonObject &obj, const QString &section, const char *key, QString &out,
                QStringList &warnings)
{
    const QJsonValue v = obj.value(QLatin1String(key));
    if (v.isUndefined())
        return;
    if (v.isString())
        out = v.toString().trimmed();
    else
        warnings << QObject::tr("%1.%2 : texte attendu").arg(section, QLatin1String(key));
}

// Comme readString, espaces de bord gardés (mot de passe).
void readSecret(const QJsonObject &obj, const QString &section, const char *key, QString &out, QStringList &warnings)
{
    const QJsonValue v = obj.value(QLatin1String(key));
    if (v.isString())
        out = v.toString();
    else if (!v.isUndefined())
        warnings << QObject::tr("%1.%2 : texte attendu").arg(section, QLatin1String(key));
}

// Une valeur parmi quelques noms ; un nom inconnu garde le défaut.
template<typename T>
void readChoice(const QJsonObject &obj, const QString &section, const char *key,
                const QList<std::pair<QString, T>> &choices, T &out, QStringList &warnings)
{
    if (!obj.contains(QLatin1String(key)))
        return;
    const QString text = obj.value(QLatin1String(key)).toString().trimmed().toLower();
    QStringList names;
    for (const auto &[name, value] : choices) {
        if (name == text) {
            out = value;
            return;
        }
        names << name;
    }
    warnings << QObject::tr("%1.%2 : %3 attendu").arg(section, QLatin1String(key), names.join(QStringLiteral(", ")));
}

} // namespace

Config::Config(const QString &path, QObject *parent)
    : QObject(parent)
    , m_path(path)
{
}

QString Config::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + QStringLiteral("/inkwell/config.json");
}

bool Config::load()
{
    m_lastError.clear();
    QFile file(m_path);
    if (!file.exists()) {
        apply(QJsonObject());   // tout par défaut
        Q_EMIT changed();
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        m_lastError = tr("%1 : %2").arg(m_path, file.errorString());
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(JsonText::stripComments(file.readAll()), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        m_lastError = tr("%1 : JSON invalide à la position %2 (%3)")
                          .arg(m_path).arg(parseError.offset).arg(parseError.errorString());
        return false;
    }
    if (!doc.isObject()) {
        m_lastError = tr("%1 : un objet JSON { … } est attendu").arg(m_path);
        return false;
    }
    apply(doc.object());
    Q_EMIT changed();
    return true;
}

void Config::apply(const QJsonObject &root)
{
    // On repart des défauts : une clé retirée du fichier reprend sa valeur par défaut.
    m_warnings.clear();
    EditorSettings editor;
    QString themeName = ThemeCatalog::defaultId();

    readString(root, QStringLiteral("(racine)"), "theme", themeName, m_warnings);
    if (!ThemeCatalog::contains(themeName)) {
        m_warnings << tr("theme : « %1 » inconnu, voir la liste en tête de config.json").arg(themeName);
        themeName = ThemeCatalog::defaultId();
    }

    m_transferTheme = readAppColor(root, QStringLiteral("(racine)"), "transferTheme", AppColor::App::Transfer);
    m_mailTheme = readAppColor(root.value(QLatin1String("mail")).toObject(), QStringLiteral("mail"), "theme",
                               AppColor::App::Mail);
    m_appBar = true;
    readBool(root, QStringLiteral("(racine)"), "appBar", m_appBar, m_warnings);

    const QJsonValue editorValue = root.value(QLatin1String("editor"));
    if (editorValue.isObject()) {
        const QJsonObject e = editorValue.toObject();
        const QString s = QStringLiteral("editor");
        readString(e, s, "fontFamily", editor.fontFamily, m_warnings);
        readInt(e, s, "fontSize", 6, 72, editor.fontSize, m_warnings);
        readInt(e, s, "tabWidth", 1, 16, editor.tabWidth, m_warnings);
        readBool(e, s, "softTabs", editor.softTabs, m_warnings);
        readBool(e, s, "showLineNumbers", editor.showLineNumbers, m_warnings);
        readBool(e, s, "highlightCurrentLine", editor.highlightCurrentLine, m_warnings);
        readBool(e, s, "matchBraces", editor.matchBraces, m_warnings);
        readBool(e, s, "folding", editor.folding, m_warnings);
        readBool(e, s, "indentGuides", editor.indentGuides, m_warnings);
        readBool(e, s, "showWhitespace", editor.showWhitespace, m_warnings);
        readBool(e, s, "wordWrap", editor.wordWrap, m_warnings);
        readBool(e, s, "autocomplete", editor.autocomplete, m_warnings);
        readInt(e, s, "autocompleteMinLength", 1, 10, editor.autocompleteMinLength, m_warnings);
        readBool(e, s, "lint", editor.lint, m_warnings);
        readBool(e, s, "restoreSession", editor.restoreSession, m_warnings);
    } else if (!editorValue.isUndefined()) {
        m_warnings << tr("editor : objet { … } attendu");
    }

    TerminalSettings terminal;
    const QJsonValue terminalValue = root.value(QLatin1String("terminal"));
    if (terminalValue.isObject()) {
        const QJsonObject t = terminalValue.toObject();
        const QString s = QStringLiteral("terminal");
        readString(t, s, "shell", terminal.shell, m_warnings);
        readString(t, s, "fontFamily", terminal.fontFamily, m_warnings);
        const int fontSize = terminal.fontSize;
        readInt(t, s, "fontSize", 0, 72, terminal.fontSize, m_warnings);
        if (terminal.fontSize > 0 && terminal.fontSize < 6) {
            m_warnings << tr("terminal.fontSize : 0 ou un entier de 6 à 72 attendu");
            terminal.fontSize = fontSize;
        }
        readString(t, s, "colorScheme", terminal.colorScheme, m_warnings);
    } else if (!terminalValue.isUndefined()) {
        m_warnings << tr("terminal : objet { … } attendu");
    }

    AiSettings ai;
    const QJsonValue aiValue = root.value(QLatin1String("ai"));
    if (aiValue.isObject()) {
        const QJsonObject a = aiValue.toObject();
        const QString s = QStringLiteral("ai");
        readString(a, s, "url", ai.url, m_warnings);
        readString(a, s, "model", ai.model, m_warnings);
        readString(a, s, "apiKey", ai.apiKey, m_warnings);
        while (ai.url.endsWith(QLatin1Char('/')))
            ai.url.chop(1);
    } else if (!aiValue.isUndefined()) {
        m_warnings << tr("ai : objet { … } attendu");
    }

    NotebookSettings notebook;
    const QJsonValue notebookValue = root.value(QLatin1String("notebook"));
    if (notebookValue.isObject()) {
        const QJsonObject n = notebookValue.toObject();
        const QString s = QStringLiteral("notebook");
        readString(n, s, "path", notebook.path, m_warnings);
        notebook.theme = readAppColor(n, s, "theme", AppColor::App::Notebook);
    } else if (!notebookValue.isUndefined()) {
        m_warnings << tr("notebook : objet { … } attendu");
    }

    QJsonObject keymap;
    const QJsonValue keymapValue = root.value(QLatin1String("keymap"));
    if (keymapValue.isObject())
        keymap = keymapValue.toObject();
    else if (!keymapValue.isUndefined())
        m_warnings << tr("keymap : objet { … } attendu");

    m_editor = editor;
    m_terminal = terminal;
    m_ai = ai;
    m_notebook = notebook;
    m_themeName = themeName;
    m_keymap = keymap;
    applyServers(root.value(QLatin1String("servers")));
    applyMail(root.value(QLatin1String("mail")));
    checkPermissions();
}

QString Config::readAppColor(const QJsonObject &obj, const QString &section, const char *key, AppColor::App app)
{
    QString value = AppColor::original(app);
    readString(obj, section, key, value, m_warnings);
    if (AppColor::isValid(value))
        return value;
    m_warnings << tr("%1.%2 : « %3 » inconnu (couleur \"#rrggbb\" ou thème)").arg(section, QLatin1String(key), value);
    return AppColor::original(app);
}

QString Config::appColor(AppColor::App app) const
{
    switch (app) {
    case AppColor::App::Notebook: return m_notebook.theme;
    case AppColor::App::Transfer: return m_transferTheme;
    case AppColor::App::Mail: break;
    }
    return m_mailTheme;
}

void Config::applyServers(const QJsonValue &value)
{
    m_servers.clear();
    if (!value.isArray()) {
        if (!value.isUndefined())
            m_warnings << tr("servers : liste [ … ] attendue");
        return;
    }
    const QJsonArray list = value.toArray();
    for (qsizetype i = 0; i < list.size(); ++i) {
        const QString section = QStringLiteral("servers[%1]").arg(i + 1);
        const QJsonObject o = list.at(i).toObject();
        ServerSettings server;
        readString(o, section, "host", server.host, m_warnings);
        if (server.host.isEmpty()) {
            m_warnings << tr("%1 : « host » manquant").arg(section);
            continue;
        }
        using Protocol = ServerSettings::Protocol;
        readChoice<Protocol>(o, section, "protocol",
                             {{QStringLiteral("sftp"), Protocol::Sftp},
                              {QStringLiteral("ftps"), Protocol::Ftps},
                              {QStringLiteral("ftp"), Protocol::Ftp}},
                             server.protocol, m_warnings);
        readInt(o, section, "port", 0, 65535, server.port, m_warnings);
        readString(o, section, "name", server.name, m_warnings);
        if (server.name.isEmpty())
            server.name = server.host;
        readString(o, section, "user", server.user, m_warnings);
        readSecret(o, section, "password", server.password, m_warnings);
        readString(o, section, "keyFile", server.keyFile, m_warnings);
        readString(o, section, "path", server.path, m_warnings);
        m_servers << server;
    }
}

void Config::applyMail(const QJsonValue &value)
{
    m_mail = MailSettings();
    if (!value.isObject()) {
        if (!value.isUndefined())
            m_warnings << tr("mail : objet { … } attendu");
        return;
    }
    const QJsonObject o = value.toObject();
    const QString s = QStringLiteral("mail");
    using Security = MailSettings::Security;
    const QList<std::pair<QString, Security>> securities = {{QStringLiteral("ssl"), Security::Ssl},
                                                            {QStringLiteral("starttls"), Security::StartTls},
                                                            {QStringLiteral("none"), Security::None}};
    readString(o, s, "name", m_mail.name, m_warnings);
    readString(o, s, "address", m_mail.address, m_warnings);
    readString(o, s, "user", m_mail.user, m_warnings);
    readSecret(o, s, "password", m_mail.password, m_warnings);
    readString(o, s, "imapHost", m_mail.imapHost, m_warnings);
    readInt(o, s, "imapPort", 1, 65535, m_mail.imapPort, m_warnings);
    readChoice(o, s, "imapSecurity", securities, m_mail.imapSecurity, m_warnings);
    readString(o, s, "smtpHost", m_mail.smtpHost, m_warnings);
    readInt(o, s, "smtpPort", 1, 65535, m_mail.smtpPort, m_warnings);
    readChoice(o, s, "smtpSecurity", securities, m_mail.smtpSecurity, m_warnings);
}

void Config::checkPermissions()
{
    bool secret = !m_mail.password.isEmpty();
    for (const ServerSettings &server : std::as_const(m_servers))
        secret = secret || !server.password.isEmpty();
    if (secret && (QFileInfo(m_path).permissions() & (QFile::ReadGroup | QFile::ReadOther)))
        m_warnings << tr("mots de passe lisibles par d'autres utilisateurs : chmod 600 %1").arg(m_path);
}

bool Config::ensureSection(const QString &section, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (!ensureFileExists(error))
        return false;
    QFile current(m_path);
    if (!current.open(QIODevice::ReadOnly))
        return fail(current.errorString());
    QByteArray data = current.readAll();
    current.close();
    const QByteArray json = JsonText::stripComments(data);   // mêmes positions que data
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return fail(tr("config.json contient une erreur, à corriger d'abord"));
    if (!doc.object().contains(section)) {
        QByteArray block = section == QLatin1String("mail") ? ConfigTemplate::mail() : ConfigTemplate::servers();
        if (doc.object().isEmpty())
            block.remove(block.lastIndexOf(','), 1);
        data.insert(json.indexOf('{') + 1, '\n' + block);
        if (!QJsonDocument::fromJson(JsonText::stripComments(data)).object().contains(section))
            return fail(tr("section « %1 » à ajouter à la main dans config.json").arg(section));
        QSaveFile file(m_path);   // lien symbolique (dotfiles) gardé
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
            return fail(file.errorString());
    }
    QFile::setPermissions(m_path, QFile::ReadOwner | QFile::WriteOwner);
    return true;
}

int Config::sectionLine(const QString &section) const
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return 0;
    const QByteArray json = JsonText::stripComments(file.readAll());
    const JsonText::Span value = JsonText::rootValue(json, section.toUtf8());
    return value.start < 0 ? 0 : static_cast<int>(json.first(value.start).count('\n')) + 1;
}

bool Config::ensureFileExists(QString *error)
{
    if (QFileInfo::exists(m_path))
        return true;
    if (!QDir().mkpath(QFileInfo(m_path).absolutePath())) {
        if (error)
            *error = tr("Impossible de créer le dossier de %1").arg(m_path);
        return false;
    }
    QSaveFile file(m_path);
    const QByteArray data = ConfigTemplate::full(m_keymapHelp);
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        || file.write(data) != data.size() || !file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

bool Config::writeTheme(const QString &id, QString *error)
{
    if (!ThemeCatalog::contains(id)) {
        if (error)
            *error = tr("thème « %1 » inconnu").arg(id);
        return false;
    }
    return writeString({}, "theme", id, error);
}

bool Config::writeAppColor(AppColor::App app, const QString &value, QString *error)
{
    if (!AppColor::isValid(value)) {
        if (error)
            *error = tr("couleur « %1 » inconnue").arg(value);
        return false;
    }
    switch (app) {
    case AppColor::App::Notebook: return writeString("notebook", "theme", value, error);
    case AppColor::App::Transfer: return writeString({}, "transferTheme", value, error);
    case AppColor::App::Mail: break;
    }
    // Section entière d'abord : créée avec sa seule couleur, elle n'aurait plus les champs du compte.
    return ensureSection(QStringLiteral("mail"), error) && writeString("mail", "theme", value, error);
}

bool Config::writeNotebookPath(const QString &path, QString *error)
{
    return writeString("notebook", "path", path, error);
}

bool Config::writeString(const QByteArray &section, const QByteArray &key, const QString &text, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (!ensureFileExists(error))
        return false;
    QFile current(m_path);
    if (!current.open(QIODevice::ReadOnly))
        return fail(current.errorString());
    QByteArray data = current.readAll();
    current.close();
    const QByteArray json = JsonText::stripComments(data);   // mêmes positions que data
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return fail(tr("config.json contient une erreur, à corriger d'abord"));

    // Texte JSON, guillemets et échappements compris : celui d'une liste d'un élément.
    QByteArray value = QJsonDocument(QJsonArray{text}).toJson(QJsonDocument::Compact);
    value = value.mid(1, value.size() - 2);

    // Objet qui contient la clé : la racine, ou la section.
    JsonText::Span object{json.indexOf('{'), json.lastIndexOf('}') + 1 - json.indexOf('{')};
    bool empty = doc.object().isEmpty();
    QByteArray entry = '"' + key + "\": " + value;
    QByteArray indent = "  ";
    if (!section.isEmpty()) {
        const JsonText::Span found = JsonText::rootValue(json, section);
        if (found.start >= 0 && json[found.start] != '{')
            return fail(tr("« %1 » à corriger à la main dans config.json").arg(QString::fromUtf8(section)));
        if (found.start >= 0) {
            object = found;
            empty = doc.object().value(QString::fromUtf8(section)).toObject().isEmpty();
            indent = "    ";
        } else {
            entry = '"' + section + "\": {\n    " + entry + "\n  }";
        }
    }
    const JsonText::Span old = indent.size() == 4 || section.isEmpty()
        ? JsonText::rootValue(json.mid(object.start, object.length), key) : JsonText::Span{};
    // Un objet ou une liste à la place du texte : à l'utilisateur de voir.
    if (old.start >= 0 && QByteArrayView("{[").contains(json[object.start + old.start]))
        return fail(tr("clé « %1 » à changer à la main dans config.json").arg(QString::fromUtf8(key)));
    if (old.start >= 0)
        data.replace(object.start + old.start, old.length, value);
    else
        data.insert(object.start + 1, '\n' + indent + entry + (empty ? "\n" : ","));

    // Dernière sécurité : on n'écrit que ce qui se relit avec la bonne valeur.
    const QJsonObject root = QJsonDocument::fromJson(JsonText::stripComments(data)).object();
    const QJsonObject holder = section.isEmpty() ? root : root.value(QString::fromUtf8(section)).toObject();
    if (holder.value(QString::fromUtf8(key)).toString() != text)
        return fail(tr("clé « %1 » à changer à la main dans config.json").arg(QString::fromUtf8(key)));

    // Droits et lien symbolique (dotfiles) gardés par QSaveFile.
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        return fail(file.errorString());
    return true;
}
