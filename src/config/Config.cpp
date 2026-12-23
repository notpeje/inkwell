#include "config/Config.h"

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

// Sections commentées, écrites dans un fichier neuf ou ajoutées à un ancien (ensureSection).
QByteArray serversBlock()
{
    return QByteArrayLiteral(
        "  // Transferts de fichiers : un bloc { … } par serveur, séparés par des virgules.\n"
        "  // Mots de passe en clair : ne partage pas ce fichier.\n"
        "  //   protocol : \"sftp\" (SSH, conseillé), \"ftps\" (FTP chiffré), \"ftp\" (tout passe en clair).\n"
        "  //   port : 0 = celui du protocole. path : dossier ouvert à la connexion, \"\" = l'accueil.\n"
        "  //   keyFile (sftp) : clé SSH, ex. \"~/.ssh/id_ed25519\" ; password est alors sa phrase de passe.\n"
        "  // Modèle à recopier entre les crochets, sans les // :\n"
        "  //   { \"name\": \"Mon site\", \"protocol\": \"sftp\", \"host\": \"exemple.fr\", \"port\": 0,\n"
        "  //     \"user\": \"moi\", \"password\": \"\", \"keyFile\": \"\", \"path\": \"\" }\n"
        "  \"servers\": [\n"
        "  ],\n");
}

QByteArray mailBlock()
{
    return QByteArrayLiteral(
        "  // Mail : une boîte, lue en IMAP, envoi en SMTP. Rien ne se connecte avant d'ouvrir l'appli.\n"
        "  // Gmail : imap.gmail.com et smtp.gmail.com, avec un « mot de passe d'application ».\n"
        "  \"mail\": {\n"
        "    // Couleur de l'appli (menu de la barre d'état) : \"#rrggbb\", ou un thème (voir CONFIG.md).\n"
        "    \"theme\": \"mail\",\n"
        "    // Ton nom et ton adresse, vus par les destinataires.\n"
        "    \"name\": \"\",\n"
        "    \"address\": \"\",\n"
        "    // Identifiant ; \"\" = l'adresse.\n"
        "    \"user\": \"\",\n"
        "    // Mot de passe, en clair : ne partage pas ce fichier.\n"
        "    \"password\": \"\",\n"
        "    // Sécurité : \"ssl\" (ports 993 et 465) ou \"starttls\" (ports 143 et 587).\n"
        "    \"imapHost\": \"\",\n"
        "    \"imapPort\": 993,\n"
        "    \"imapSecurity\": \"ssl\",\n"
        "    \"smtpHost\": \"\",\n"
        "    \"smtpPort\": 465,\n"
        "    \"smtpSecurity\": \"ssl\"\n"
        "  },\n");
}

struct Span
{
    qsizetype start = -1;
    qsizetype length = 0;
};

// Valeur (guillemets compris) de la clé de premier niveau dans un JSON valide, sans
// commentaires, objets et listes compris. Clé répétée : la dernière, comme QJsonDocument.
// start = -1 : absente.
Span rootValue(const QByteArray &json, const QByteArray &key)
{
    Span found;
    int depth = 0;
    bool wanted = false;   // la valeur qui vient est celle de la clé
    qsizetype nested = -1; // début de la valeur cherchée, si c'est un objet ou une liste
    for (qsizetype i = 0; i < json.size(); ++i) {
        const char c = json[i];
        if (c == '"') {
            const qsizetype start = i++;
            while (i < json.size() && json[i] != '"')
                i += json[i] == '\\' ? 2 : 1;
            qsizetype next = i + 1;
            while (next < json.size() && QByteArrayView(" \t\r\n").contains(json[next]))
                ++next;
            const bool isKey = next < json.size() && json[next] == ':';
            if (wanted)
                found = {start, i + 1 - start};
            wanted = depth == 1 && isKey && json.mid(start + 1, i - start - 1) == key;
            if (isKey)
                i = next;
        } else if (c == '{' || c == '[') {
            if (wanted)
                nested = i;
            ++depth;
            wanted = false;
        } else if (c == '}' || c == ']') {
            --depth;
            wanted = false;
            if (depth == 1 && nested >= 0) {
                found = {nested, i + 1 - nested};
                nested = -1;
            }
        } else if (wanted && !QByteArrayView(" \t\r\n").contains(c)) {
            // Ni texte ni objet (nombre, true, null…) : jusqu'au séparateur.
            const qsizetype start = i;
            while (i < json.size() && !QByteArrayView(" \t\r\n,}").contains(json[i]))
                ++i;
            found = {start, i - start};
            wanted = false;
            --i;
        }
    }
    return found;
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

QByteArray Config::defaultJson(const QByteArray &keymapHelp)
{
    // Écrit à la main pour l'ordre et les commentaires ; un test vérifie qu'il redonne
    // exactement les défauts d'EditorSettings. Toute nouvelle option s'ajoute ici.
    return QByteArrayLiteral(
        "// Configuration d'Inkwell : seul endroit où régler l'éditeur.\n"
        "// Enregistrer ce fichier (dans Inkwell ou ailleurs) applique les changements aussitôt.\n"
        "// Une clé absente ou invalide reprend sa valeur par défaut (celles écrites ici).\n"
        "// JSON avec commentaires // et /* */ ; pas de virgule après le dernier élément.\n"
        "{\n"
        "  // Thème de l'éditeur, de la fenêtre et du terminal. Enregistrer ce fichier\n"
        "  // l'applique aussitôt : essaie-les ! Chaque lien montre le thème d'origine.\n")
        + ThemeCatalog::configHelp()
        + "  \"theme\": \"" + ThemeCatalog::defaultId().toLatin1() + "\",\n"
        + QByteArrayLiteral(
        "\n"
        "  // Barre des applis à gauche : code, cahier, transferts, mail (true / false).\n"
        "  \"appBar\": true,\n"
        "  // Couleur des transferts (menu de la barre d'état) : \"#rrggbb\", ou un thème listé plus haut.\n"
        "  \"transferTheme\": \"transferts\",\n"
        "\n"
        "  \"editor\": {\n"
        "    // Police ; \"\" = police à chasse fixe du système. Ex. : \"DejaVu Sans Mono\".\n"
        "    \"fontFamily\": \"\",\n"
        "    // Taille de la police en points, de 6 à 72.\n"
        "    \"fontSize\": 10,\n"
        "    // Largeur d'une tabulation et d'un niveau d'indentation, de 1 à 16.\n"
        "    \"tabWidth\": 4,\n"
        "    // true : la touche Tab insère des espaces ; false : un caractère tabulation.\n"
        "    \"softTabs\": true,\n"
        "    // Marge des numéros de ligne (true / false).\n"
        "    \"showLineNumbers\": true,\n"
        "    // Fond distinct pour la ligne du curseur (true / false).\n"
        "    \"highlightCurrentLine\": true,\n"
        "    // Surligne la parenthèse, l'accolade ou le crochet apparié (true / false).\n"
        "    \"matchBraces\": true,\n"
        "    // Marge de pliage des blocs, pour les fichiers colorés (true / false).\n"
        "    \"folding\": true,\n"
        "    // Guides verticaux d'indentation (true / false).\n"
        "    \"indentGuides\": true,\n"
        "    // Affiche espaces (·) et tabulations (→) (true / false).\n"
        "    \"showWhitespace\": false,\n"
        "    // Retour à la ligne automatique des lignes longues (true / false).\n"
        "    \"wordWrap\": false,\n"
        "    // Liste de complétion pendant la frappe : snippets et mots des onglets ouverts\n"
        "    // (true / false). ctrl-space l'ouvre à la demande dans tous les cas.\n"
        "    \"autocomplete\": true,\n"
        "    // Nombre de lettres tapées avant que la liste s'ouvre, de 1 à 10.\n"
        "    \"autocompleteMinLength\": 3,\n"
        "    // Souligne les erreurs pendant la frappe : ruff pour Python, shellcheck pour Bash,\n"
        "    // s'ils sont installés (true / false).\n"
        "    \"lint\": true,\n"
        "    // Au lancement, rouvre les onglets du projet ; lancé sans dossier depuis le menu du\n"
        "    // bureau, rouvre le dernier projet (true / false).\n"
        "    \"restoreSession\": true\n"
        "  },\n"
        "\n"
        "  // Terminal intégré (ctrl-shift-t).\n"
        "  \"terminal\": {\n"
        "    // Programme lancé ; \"\" = $SHELL, sinon /bin/bash. Ex. : \"/usr/bin/zsh\".\n"
        "    \"shell\": \"\",\n"
        "    // Police ; \"\" = celle de l'éditeur.\n"
        "    \"fontFamily\": \"\",\n"
        "    // Taille en points, de 6 à 72 ; 0 = celle de l'éditeur.\n"
        "    \"fontSize\": 0,\n"
        "    // Couleurs : \"\" = celles du thème. Sinon un schéma de QTermWidget : Linux,\n"
        "    // Solarized, SolarizedLight, Tango, Ubuntu, WhiteOnBlack, DarkPastels,\n"
        "    // BlackOnWhite, BreezeModified, Falcon, GreenOnBlack…\n"
        "    \"colorScheme\": \"\"\n"
        "  },\n"
        "\n"
        "  // IA, toute API compatible OpenAI (clic droit sur une sélection : « IA : commenter »).\n"
        "  // Rien n'est envoyé tant qu'on ne lance pas une commande IA.\n"
        "  \"ai\": {\n"
        "    // Adresse de base de l'API, sans /chat/completions. Ex. : OpenAI\n"
        "    // \"https://api.openai.com/v1\", Mistral \"https://api.mistral.ai/v1\",\n"
        "    // Ollama \"http://localhost:11434/v1\", LM Studio \"http://localhost:1234/v1\".\n"
        "    \"url\": \"https://api.openai.com/v1\",\n"
        "    // Modèle ; \"\" = IA désactivée. Ex. : \"gpt-4o-mini\", \"mistral-small-latest\".\n"
        "    \"model\": \"\",\n"
        "    // Clé d'API, en clair dans ce fichier (chmod 600 conseillé) ; \"\" = aucune.\n"
        "    \"apiKey\": \"\"\n"
        "  },\n"
        "\n"
        "  // Mode cahier (ctrl-shift-n) : des notes Markdown dans leur propre dossier, à part du projet.\n"
        "  // Elles s'enregistrent toutes seules.\n"
        "  \"notebook\": {\n"
        "    // Dossier du cahier, ex. : \"~/cahier\" ; \"\" = demandé à la première bascule.\n"
        "    \"path\": \"\",\n"
        "    // Couleur du cahier (menu de la barre d'état) : \"#rrggbb\", ou un thème listé plus haut.\n"
        "    \"theme\": \"cahier\"\n"
        "  },\n"
        "\n")
        + serversBlock() + '\n' + mailBlock() + '\n'
        + (keymapHelp.isEmpty()
               ? QByteArrayLiteral("  // Raccourcis clavier : \"identifiant-de-commande\": \"ctrl-shift-x\" (voir CONFIG.md).\n")
               : keymapHelp)
        + QByteArrayLiteral(
        "  \"keymap\": {}\n"
        "}\n");
}

QByteArray Config::stripComments(const QByteArray &json)
{
    QByteArray out = json;
    const qsizetype n = out.size();
    bool inString = false;
    for (qsizetype i = 0; i < n; ++i) {
        const char c = out[i];
        if (inString) {
            if (c == '\\')
                ++i;                       // caractère échappé, y compris \"
            else if (c == '"')
                inString = false;
        } else if (c == '"') {
            inString = true;
        } else if (c == '/' && i + 1 < n && out[i + 1] == '/') {
            while (i < n && out[i] != '\n')
                out[i++] = ' ';
        } else if (c == '/' && i + 1 < n && out[i + 1] == '*') {
            out[i] = out[i + 1] = ' ';
            i += 2;
            while (i < n && !(out[i] == '*' && i + 1 < n && out[i + 1] == '/')) {
                if (out[i] != '\n')
                    out[i] = ' ';
                ++i;
            }
            if (i < n) {                   // « */ » trouvé ; sinon le JSON restera invalide
                out[i] = out[i + 1] = ' ';
                ++i;
            }
        }
    }
    return out;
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
    const QJsonDocument doc = QJsonDocument::fromJson(stripComments(file.readAll()), &parseError);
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
    const QByteArray json = stripComments(data);   // mêmes positions que data
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return fail(tr("config.json contient une erreur, à corriger d'abord"));
    if (!doc.object().contains(section)) {
        QByteArray block = section == QLatin1String("mail") ? mailBlock() : serversBlock();
        if (doc.object().isEmpty())
            block.remove(block.lastIndexOf(','), 1);
        data.insert(json.indexOf('{') + 1, '\n' + block);
        if (!QJsonDocument::fromJson(stripComments(data)).object().contains(section))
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
    const QByteArray json = stripComments(file.readAll());
    const Span value = rootValue(json, section.toUtf8());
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
    const QByteArray data = defaultJson(m_keymapHelp);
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
    const QByteArray json = stripComments(data);   // mêmes positions que data
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return fail(tr("config.json contient une erreur, à corriger d'abord"));

    // Texte JSON, guillemets et échappements compris : celui d'une liste d'un élément.
    QByteArray value = QJsonDocument(QJsonArray{text}).toJson(QJsonDocument::Compact);
    value = value.mid(1, value.size() - 2);

    // Objet qui contient la clé : la racine, ou la section.
    Span object{json.indexOf('{'), json.lastIndexOf('}') + 1 - json.indexOf('{')};
    bool empty = doc.object().isEmpty();
    QByteArray entry = '"' + key + "\": " + value;
    QByteArray indent = "  ";
    if (!section.isEmpty()) {
        const Span found = rootValue(json, section);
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
    const Span old = indent.size() == 4 || section.isEmpty()
        ? rootValue(json.mid(object.start, object.length), key) : Span{};
    // Un objet ou une liste à la place du texte : à l'utilisateur de voir.
    if (old.start >= 0 && QByteArrayView("{[").contains(json[object.start + old.start]))
        return fail(tr("clé « %1 » à changer à la main dans config.json").arg(QString::fromUtf8(key)));
    if (old.start >= 0)
        data.replace(object.start + old.start, old.length, value);
    else
        data.insert(object.start + 1, '\n' + indent + entry + (empty ? "\n" : ","));

    // Dernière sécurité : on n'écrit que ce qui se relit avec la bonne valeur.
    const QJsonObject root = QJsonDocument::fromJson(stripComments(data)).object();
    const QJsonObject holder = section.isEmpty() ? root : root.value(QString::fromUtf8(section)).toObject();
    if (holder.value(QString::fromUtf8(key)).toString() != text)
        return fail(tr("clé « %1 » à changer à la main dans config.json").arg(QString::fromUtf8(key)));

    // Droits et lien symbolique (dotfiles) gardés par QSaveFile.
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        return fail(file.errorString());
    return true;
}
