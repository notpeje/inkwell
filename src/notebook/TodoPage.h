#pragma once

// Page d'une liste de tâches : champ d'ajout, tâches à faire (cocher, modifier, glisser pour
// réordonner), puis tâches faites repliées en bas. Ni fichier ni onglet : voir TodoTab.

#include "notebook/TodoList.h"

#include <QWidget>

#include <functional>

class QAction;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QScrollArea;
class QToolButton;
class Theme;
class TodoDelegate;
class TodoFilterBar;

class TodoPage : public QWidget
{
    Q_OBJECT

public:
    explicit TodoPage(QWidget *parent = nullptr);

    TodoList *list() const { return m_list; }
    QLineEdit *field() const { return m_field; }
    QLineEdit *tagField() const { return m_tagField; }
    QLineEdit *searchField() const { return m_search; }
    TodoFilterBar *filterBar() const { return m_filterBar; }
    // Filtres en cours : recherche, tag, période.
    TodoList::Filter filter() const;
    // ctrl-f : champ de recherche (sur le texte des tâches seulement).
    void focusSearch();
    QListWidget *pendingView() const { return m_pending; }
    QListWidget *doneView() const { return m_done; }
    QToolButton *doneToggle() const { return m_doneToggle; }

    void setTheme(const Theme &theme);
    // Question du nouveau tag (tests) ; par défaut, un dialogue.
    void setTagAsker(std::function<QString(const QString &current)> asker) { m_askTag = std::move(asker); }
    // Commande de la fenêtre (core:undo, core:copy…) : vrai si la page l'a prise.
    bool runCommand(const QString &id);
    // Tâches choisies de la liste qui a le focus (ou des à faire), dans l'ordre affiché.
    QStringList selectedIds() const;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    // Touche laissée par le champ ou les listes (entrée…) : jamais jusqu'au texte caché dessous.
    void keyPressEvent(QKeyEvent *event) override;
    // Tab / shift-tab entre tag, texte, listes et recherche. La page est posée sur l'éditeur, qui
    // refuse de rendre le focus (il garde tab pour le texte) : elle fait le tour elle-même.
    bool focusNextPrevChild(bool next) override;

private:
    void rebuild();
    void fill(QListWidget *view, int from, int to);
    void itemChanged(QListWidgetItem *item);
    void syncOrder();
    void deleteSelected();
    void addTask();
    // Demande le nouveau tag de la tâche id.
    void askTag(const QString &id);
    void moveSelected(int step);
    void copySelected();
    void paste();
    QListWidget *activeView() const;
    QLineEdit *focusedLineEdit() const;
    void updateDoneToggle();

    TodoList *m_list;
    TodoDelegate *m_delegate;
    QLabel *m_title;
    QLabel *m_summary;
    QLineEdit *m_field;
    QLineEdit *m_tagField;
    QLineEdit *m_search;
    TodoFilterBar *m_filterBar;
    QAction *m_searchIcon;
    QScrollArea *m_scroll;
    QListWidget *m_pending;
    QToolButton *m_doneToggle;
    QListWidget *m_done;
    std::function<QString(const QString &)> m_askTag;
    bool m_rebuilding = false;
    bool m_orderPending = false;
};
