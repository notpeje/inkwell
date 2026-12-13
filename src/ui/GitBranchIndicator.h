#pragma once

// Branche Git du projet dans la barre d'état (« ⎇ main ↑1 ↓2 »), comme Pulsar : avance et
// retard sur la branche amont, commit court si HEAD est détaché. Masqué hors dépôt.
// Infobulle : amont et nombre de fichiers modifiés. Cliquable : changer de branche.

#include "ui/StatusItem.h"

#include <QPointer>

class GitRepository;

class GitBranchIndicator : public StatusItem
{
    Q_OBJECT

public:
    explicit GitBranchIndicator(QWidget *parent = nullptr);

    // Dépôt suivi (non propriétaire) ; nullptr : masqué.
    void setRepository(GitRepository *repository);

    // Texte affiché pour un état : « ⎇ main », « ⎇ main ↑1 ↓2 ».
    static QString label(const QString &head, int ahead, int behind);

private:
    void refresh();

    QPointer<GitRepository> m_repository;
};
