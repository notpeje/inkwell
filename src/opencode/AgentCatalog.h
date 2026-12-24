#pragma once

// Fichiers d'opencode à montrer dans l'appli « Agents » : agents, commandes, skills et
// réglages, partout (~/.config/opencode) ou dans un projet (.opencode et racine).
// Seuls des emplacements connus sont listés : jamais les clés d'API (auth.json).

#include "opencode/AgentFile.h"

#include <QList>
#include <QString>
#include <QStringList>

class AgentCatalog
{
public:
    enum class Kind { Agent, Command, Skill, Setting };

    struct Entry
    {
        Kind kind = Kind::Agent;
        QString name;      // nom pour opencode (« equipe/relecteur »), ou nom du fichier
        QString path;      // tel que rangé : un lien reste un lien
        QString project;   // racine du projet ; vide : partout
        AgentFile agent;   // Kind::Agent
        QString file;      // chemin réel, celui des onglets
    };

    static constexpr int MaxFiles = 500;                 // par emplacement
    static constexpr qint64 MaxHeader = 64 * 1024;       // lu au début d'un fichier

    // ~/.config/opencode (selon XDG_CONFIG_HOME).
    static QString globalDir();
    // Dossier des agents, partout (project vide) ou d'un projet.
    static QString agentsDir(const QString &project, const QString &globalDir);

    // Chefs, puis agents, commandes, skills et réglages ; project vide : globalDir.
    static QList<Entry> scan(const QString &project, const QString &globalDir);
    // Dossiers à surveiller pour refaire la liste.
    static QStringList watchedDirs(const QString &project, const QString &globalDir);
};
