#pragma once

// Configuration utilisateur : ~/.config/inkwell/config.json, seul moyen de régler Inkwell
// (aucun écran de configuration ; le menu des thèmes écrit dans ce fichier). Créé au premier lancement avec toutes les clés, chacune
// commentée avec ses valeurs possibles : les commentaires // et /* */ sont acceptés.
//
// Fichier absent : valeurs par défaut. JSON invalide : l'erreur est gardée dans
// lastError() et les valeurs précédentes restent en place (au démarrage, les défauts) ;
// une faute de frappe pendant l'édition du fichier ne casse donc pas l'éditeur.
// Clé de mauvais type ou hors bornes : défaut pour cette clé, avertissement dans warnings().

#include "config/AiSettings.h"
#include "config/EditorSettings.h"
#include "config/MailSettings.h"
#include "config/NotebookSettings.h"
#include "config/ServerSettings.h"
#include "config/TerminalSettings.h"
#include "editor/AppColor.h"
#include "editor/ThemeCatalog.h"

#include <QJsonObject>
#include <QObject>
#include <QStringList>

class Config : public QObject
{
    Q_OBJECT

public:
    explicit Config(const QString &path, QObject *parent = nullptr);

    // ~/.config/inkwell/config.json (selon XDG_CONFIG_HOME).
    static QString defaultPath();
    // Contenu écrit à la création du fichier : toutes les clés, valeurs par défaut,
    // commentaires qui décrivent chaque option. keymapHelp : lignes de commentaire placées
    // avant la section « keymap » (KeymapManager::configHelp) ; vide : renvoi à la doc.
    static QByteArray defaultJson(const QByteArray &keymapHelp = {});
    // Remplace les commentaires // et /* */ (hors chaînes) par des espaces ; les retours
    // à la ligne et les positions sont conservés pour les messages d'erreur.
    static QByteArray stripComments(const QByteArray &json);

    QString path() const { return m_path; }

    // Relit le fichier et émet changed(). false si le JSON est invalide ou illisible.
    bool load();
    // Crée le fichier avec defaultJson() s'il n'existe pas, lisible par l'utilisateur seul
    // (il peut recevoir une clé d'API). false si l'écriture échoue.
    bool ensureFileExists(QString *error = nullptr);
    // Écrit la clé « theme » dans le fichier (créé au besoin), et elle seule : commentaires et
    // mise en forme gardés. Ne relit pas : load() ensuite. false (et message) si le JSON est
    // invalide ou le fichier non inscriptible : rien n'est alors changé.
    bool writeTheme(const QString &id, QString *error = nullptr);
    // Idem pour la couleur d'une appli (valeur d'AppColor) ; le thème du code n'est pas touché.
    bool writeAppColor(AppColor::App app, const QString &value, QString *error = nullptr);
    // Idem pour « notebook.path » (section ajoutée si elle manque).
    bool writeNotebookPath(const QString &path, QString *error = nullptr);
    // Ajoute au fichier la section « servers » ou « mail », commentée, si elle manque (fichier
    // créé par une version plus ancienne), et le réserve à l'utilisateur : elle recevra un mot
    // de passe. Même prudence que writeTheme.
    bool ensureSection(const QString &section, QString *error = nullptr);
    // Ligne (depuis 1) de cette section dans le fichier ; 0 : absente.
    int sectionLine(const QString &section) const;
    // Commentaires de la section keymap du fichier créé par ensureFileExists.
    void setKeymapHelp(const QByteArray &help) { m_keymapHelp = help; }

    QString lastError() const { return m_lastError; }
    QStringList warnings() const { return m_warnings; }

    const EditorSettings &editor() const { return m_editor; }
    const TerminalSettings &terminal() const { return m_terminal; }
    const AiSettings &ai() const { return m_ai; }
    const NotebookSettings &notebook() const { return m_notebook; }
    const QList<ServerSettings> &servers() const { return m_servers; }
    const MailSettings &mail() const { return m_mail; }
    // Couleur d'une appli (valeur d'AppColor).
    QString appColor(AppColor::App app) const;
    // Barre des applis affichée à gauche.
    bool appBar() const { return m_appBar; }
    QString themeName() const { return m_themeName; }
    // Surcharges de raccourcis, appliquées par KeymapManager.
    QJsonObject keymap() const { return m_keymap; }

Q_SIGNALS:
    void changed();

private:
    void apply(const QJsonObject &root);
    // Couleur d'une appli ; inconnue : fallback, avec un avertissement.
    QString readAppColor(const QJsonObject &obj, const QString &section, const char *key, AppColor::App app);
    void applyServers(const QJsonValue &value);
    void applyMail(const QJsonValue &value);
    // Mot de passe lisible par d'autres utilisateurs : avertissement.
    void checkPermissions();
    // Écrit un texte dans la clé donnée, de premier niveau (section vide) ou d'une section.
    bool writeString(const QByteArray &section, const QByteArray &key, const QString &value, QString *error);

    QString m_path;
    QString m_lastError;
    QStringList m_warnings;
    EditorSettings m_editor;
    TerminalSettings m_terminal;
    AiSettings m_ai;
    NotebookSettings m_notebook;
    QList<ServerSettings> m_servers;
    MailSettings m_mail;
    QString m_transferTheme = AppColor::original(AppColor::App::Transfer);
    QString m_mailTheme = AppColor::original(AppColor::App::Mail);
    bool m_appBar = true;
    QString m_themeName = ThemeCatalog::defaultId();
    QJsonObject m_keymap;
    QByteArray m_keymapHelp;
};
