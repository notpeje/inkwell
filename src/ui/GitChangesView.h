#pragma once

// Page des changements, à droite des éditeurs (ctrl-shift-m) : fichiers modifiés et nouveaux
// avec une case (cochée : indexé, à moitié : en partie), sous eux les différences du fichier
// choisi avec le dernier commit, puis le message et le bouton du commit.
//
// Un clic dans les différences, entrée ou un double-clic sur un fichier l'ouvrent à la bonne
// ligne. La liste est relue à l'ouverture et quand l'état Git change. Échap : ferme la page.

#include "editor/Theme.h"
#include "git/GitChanges.h"

#include <QWidget>

class DiffView;
class PanelHeader;
class QCheckBox;
class QPlainTextEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

class GitChangesView : public QWidget
{
    Q_OBJECT

public:
    explicit GitChangesView(QWidget *parent = nullptr);

    void setTheme(const Theme &theme);
    // Racine du dépôt (vide : page vidée).
    void setDir(const QString &dir);
    // Relit la liste et les différences montrées.
    void reload();
    void focusList();

    GitChanges *changes() const { return m_changes; }
    QTreeWidget *list() const { return m_list; }
    DiffView *diffView() const { return m_diff; }
    QPlainTextEdit *messageField() const { return m_message; }
    QPushButton *commitButton() const { return m_commit; }
    QCheckBox *allBox() const { return m_all; }
    QString summary() const;

Q_SIGNALS:
    void closeRequested();
    // Chemin absolu, ligne depuis 1 (0 : sans déplacer le curseur).
    void openRequested(const QString &path, int line);
    void message(const QString &text);
    void errorOccurred(const QString &error);
    // Index ou commit écrit.
    void repositoryChanged();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void fill();
    void updateControls();
    void showCurrent();
    void openCurrent(int line);
    // Ligne du premier changement montré ; 0 : aucun.
    int firstChangedLine() const;
    const GitChanges::File *fileOf(const QTreeWidgetItem *item) const;

    GitChanges *m_changes;   // enfants Qt de la page
    PanelHeader *m_header;
    QTreeWidget *m_list;
    DiffView *m_diff;
    QPlainTextEdit *m_message;
    QCheckBox *m_all;
    QPushButton *m_commit;
    Theme m_theme = Theme::dark();
    QString m_shownPath;
    bool m_filling = false;
};
