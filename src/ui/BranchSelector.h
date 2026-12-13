#pragma once

// Clic sur la branche de la barre d'état (ou git:switch-branch) : changer de branche, comme
// le choix du langage. Branches locales (l'actuelle en tête, marquée à droite, amont en
// détail), puis distantes pas encore suivies (une branche locale qui la suit est créée).
// Un nom tapé qui n'est celui d'aucune branche locale propose en dernière ligne
// « Créer la branche « nom » » (depuis HEAD). Le changement est fait par GitBranches ;
// le résultat, ou l'erreur de git (modifications locales en conflit…), part dans message().

#include "git/GitBranches.h"
#include "ui/FuzzyPopup.h"

class BranchSelector : public FuzzyPopup
{
    Q_OBJECT

public:
    explicit BranchSelector(QWidget *window);

    // Ouvre la popup pour le dépôt dont c'est la racine et lit ses branches ; déjà
    // ouverte : la ferme.
    void toggle(const QString &topLevel);
    GitBranches *git() const { return m_git; }
    // Branches affichées, dans l'ordre des éléments (sans la ligne de création).
    QList<GitBranches::Branch> branches() const { return m_branches; }
    // Élément « Créer la branche… » ; -1 s'il n'est pas proposé.
    int createItem() const { return m_createItem; }

Q_SIGNALS:
    void message(const QString &text);
    // Branche changée ou créée.
    void switched();

protected:
    QList<Row> filter(const QString &query) const override;
    void accept(int item) override;

private:
    void onListed(const QList<GitBranches::Branch> &branches);
    void onSwitched(bool ok, const QString &error);
    // Éléments d'après les branches et la saisie (ligne de création).
    void updateItems();

    GitBranches *m_git;
    QList<GitBranches::Branch> m_branches;
    QString m_current;     // branche actuelle ; vide si HEAD détaché
    QString m_target;      // branche demandée, pour le message
    int m_createItem = -1;
};
