#pragma once

// Page du graphe Git, à droite des éditeurs (même place que la page de résultats de
// recherche, une seule des deux à la fois) : en-tête (titre, nombre de commits, relire,
// fermer), puis les commits du dépôt avec leurs voies, branches et étiquettes.
// Double-clic ou Entrée : copie le commit dans le presse-papiers. Échap : ferme la page.
//
// L'historique (GitLog) n'est lu qu'à l'ouverture et sur demande (reload) : rien au
// démarrage.

#include "editor/Theme.h"

#include <QWidget>

class GitGraphDelegate;
class GitLog;
class GitLogModel;
class QLabel;
class QTreeView;

class GitGraphView : public QWidget
{
    Q_OBJECT

public:
    explicit GitGraphView(QWidget *parent = nullptr);

    void setTheme(const Theme &theme);
    // Racine du dépôt (vide : page vidée).
    void setDir(const QString &dir);
    QString dir() const;
    // Relit l'historique ; la sélection suit son commit.
    void reload();

    GitLog *log() const { return m_log; }
    GitLogModel *model() const { return m_model; }
    QTreeView *tree() const { return m_tree; }
    QString summary() const;
    // Donne le focus à la liste.
    void focusList();

Q_SIGNALS:
    void closeRequested();
    void message(const QString &text);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void onLoaded(bool changed);
    void copyOid(const QModelIndex &index);
    void updateSummary();

    GitLog *m_log;   // enfants Qt de la page
    GitLogModel *m_model;
    GitGraphDelegate *m_delegate;
    QLabel *m_title;
    QLabel *m_summary;
    QTreeView *m_tree;
};
