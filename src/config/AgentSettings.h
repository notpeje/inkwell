#pragma once

// Appli « Agents » (section « opencode » de config.json).

#include <QMap>
#include <QString>
#include <QStringList>

struct AgentSettings
{
    QString program;                      // vide : cherché (AgentRuns::findProgram)
    QMap<QString, QStringList> folders;   // agent → dossiers où le lancer, « ~ » accepté

    bool operator==(const AgentSettings &) const = default;
};
