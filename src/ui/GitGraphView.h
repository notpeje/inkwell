#pragma once

// Page du graphe Git, à droite des éditeurs (même place que la page de résultats de
// recherche, une seule des deux à la fois) : en-tête (titre, nombre de commits, relire,
// fermer), puis, coupés en deux, les commits du dépôt avec leurs voies, branches et
// étiquettes, et sous eux les modifications du commit choisi (clic ou flèches), en lecture
// seule avec la coloration des diffs. En tête, une ligne « Modifications en cours » montre
// ce qui n'est pas encore committé. ctrl-c : copie le commit. Échap : ferme la page.
//
// L'historique (GitLog) n'est lu qu'à l'ouverture et sur demande (reload), les
// modifications (GitShow) qu'au choix d'une ligne : rien au démarrage.

#include "editor/Theme.h"

#include <QWidget>

class GitGraphDelegate;
class GitLog;
class GitLogModel;
class GitShow;
class QLabel;
class QSplitter;
class QTimer;
class QTreeView;
class QsciLexerDiff;
class QsciScintilla;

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
    // Ligne « Modifications en cours » en tête (present), reliée au commit de HEAD. Si elle
    // est choisie, ses modifications sont relues.
    void setWorkingChanges(bool present, const QString &headOid);

    GitLog *log() const { return m_log; }
    GitLogModel *model() const { return m_model; }
    QTreeView *tree() const { return m_tree; }
    GitShow *gitShow() const { return m_show; }
    QsciScintilla *diffView() const { return m_diff; }
    QString summary() const;
    // Ligne « commit · date · auteur » au-dessus des modifications.
    QString details() const;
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
    // Modifications de la ligne courante (regroupé : les flèches tenues ne lancent pas git
    // à chaque ligne) ; force : relues même si c'est la ligne déjà montrée.
    void showCurrent(bool force = false);
    void onShown(const QString &text);
    void setDiffText(const QString &text);
    // Sujet et détail au-dessus des modifications ; vides : masqués.
    void showDetails(const QString &subject, const QString &details);

    GitLog *m_log;   // enfants Qt de la page
    GitLogModel *m_model;
    GitGraphDelegate *m_delegate;
    GitShow *m_show;
    QLabel *m_title;
    QLabel *m_summary;
    QSplitter *m_split;
    QTreeView *m_tree;
    QsciScintilla *m_diff;
    QLabel *m_subject;
    QLabel *m_details;
    QsciLexerDiff *m_lexer;
    QTimer *m_showTimer;
    QString m_shownKey;   // ligne montrée : oid, ou WorkingKey ; vide : aucune
    bool m_hasHead = false;
};
