#pragma once

// En-tête d'un agent opencode (fichier Markdown) : ce qu'il faut savoir avant de le lancer.
// Lecture seule, sur le sous-ensemble de YAML utile ; formats V2 (« permissions ») et V1
// (« permission », « tools »). Ce qui n'est pas compris est signalé, jamais deviné.
// Pur : rien n'est lu sur le disque.
//
// opencode.json peut ajouter des règles : on montre celles du fichier, pas un résultat final.

#include <QList>
#include <QString>
#include <QStringList>

struct AgentRule
{
    QString action;     // « shell », « edit », « subagent », « * »…
    QString resource;   // « * » : tout
    QString effect;     // « allow », « ask », « deny »

    bool operator==(const AgentRule &) const = default;
};

struct AgentFile
{
    QString name;   // clé « name » ; vide : nom du fichier
    QString description;
    QString mode;   // vide : celui d'opencode (primary)
    QString model;
    bool disabled = false;
    QList<AgentRule> rules;     // dans l'ordre : la dernière qui convient l'emporte
    bool rulesUnread = false;   // écrites d'une façon non comprise

    static AgentFile parse(const QString &text);

    bool isSubagent() const { return mode == QLatin1String("subagent"); }
    // Agents qu'une règle autorise nommément à appeler, dans l'ordre du fichier.
    QStringList calls() const;
    // Un chef enchaîne d'autres agents.
    bool isChief() const { return !calls().isEmpty(); }
    // Sans règle contraire, opencode laisse agir hors du dossier. « ask » est refusé à un
    // agent lancé seul.
    bool mayLeaveFolder() const;
};
