#pragma once

// Pages Git à droite des éditeurs : graphe (git:graph) et changements (git:changes), créées
// au premier usage et tenues à jour avec le dépôt du projet.

#include "app/MessageTime.h"

#include <QObject>

class Config;
class GitChangesView;
class GitGraphView;
class GitRepository;
class SidePages;
class Theme;

class GitPages : public QObject
{
    Q_OBJECT

public:
    GitPages(const Config *config, SidePages *pages, QObject *parent = nullptr);

    void setRepository(GitRepository *repository);
    void applyTheme(const Theme &theme);
    // Montre la page, ou la cache si elle est visible.
    void toggleGraph();
    void toggleChanges();
    // Montre les changements de ce projet, tout juste ouvert, dès que son dépôt est lu ; rien
    // s'il n'y en a pas, ou si un autre projet a pris sa place.
    void showChangesWhenKnown(const QString &dir);

    GitGraphView *graph() const { return m_graph; }         // nullptr avant le premier usage
    GitChangesView *changes() const { return m_changes; }   // idem

Q_SIGNALS:
    void message(const QString &text, MessageTime time);
    void openRequested(const QString &path, int line);

private:
    bool checkRepository();   // faux (et message) sans dépôt
    GitGraphView *ensureGraph();
    GitChangesView *ensureChanges();
    void showPendingChanges();
    // Dépôt changé : graphe visible relu (ou fermé si le dossier n'est plus un dépôt).
    void onRepositoryChanged();
    // Ligne « Modifications en cours » du graphe.
    void updateWorkingChanges();

    const Config *m_config;
    SidePages *m_pages;
    GitRepository *m_repository = nullptr;
    GitGraphView *m_graph = nullptr;
    GitChangesView *m_changes = nullptr;
    QString m_changesWanted;   // projet de showChangesWhenKnown, en attente
};
