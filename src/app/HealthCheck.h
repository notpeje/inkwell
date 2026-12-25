#pragma once

// État de santé de l'installation (« ik --doctor ») : outils facultatifs, configuration,
// dossier d'état, icônes. Chaque problème vient avec ce qu'il faut faire. Rien n'est écrit
// ni installé, et aucune fenêtre n'est nécessaire (marche par SSH).

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>

class HealthCheck
{
    Q_DECLARE_TR_FUNCTIONS(HealthCheck)

public:
    struct Item
    {
        QString name;
        bool ok = false;
        QString detail;     // version, chemin, ou ce qui manque
        QStringList fixes;  // commandes ou gestes à faire ; vide si tout va bien
    };

    static QList<Item> run(const QString &configPath, const QString &stateDir);
    static QString report(const QList<Item> &items);
    static bool allOk(const QList<Item> &items);

    static Item config(const QString &path);
    // Dossier inscriptible, ou qui pourra être créé.
    static Item stateDir(const QString &dir);
    // executable vide : outil absent. Sinon « --version » est lancé, il doit répondre.
    static Item tool(const QString &name, const QString &executable, const QString &purpose, const QString &install);
    // ruff n'est pas dans Debian : uv, sinon pipx, sinon pipx à installer d'abord.
    static QString ruffInstall(bool hasUv, bool hasPipx);
};
