#pragma once

// Volet de fichiers (local ou distant) : titre, chemin modifiable, dossier parent, relire,
// liste. Il ne sait pas d'où viennent les fichiers ; TransferSpace lui donne un modèle.

#include <QModelIndexList>
#include <QWidget>

class PanelButton;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QTreeView;

class FilePane : public QWidget
{
    Q_OBJECT

public:
    explicit FilePane(const QString &title, QWidget *parent = nullptr);

    QTreeView *view() const { return m_view; }
    void setPath(const QString &path);
    QString path() const { return m_path; }
    // Bouton ajouté à la ligne de titre.
    void addButton(QWidget *button);
    // Message à la place de la liste ; vide : la liste.
    void setPlaceholder(const QString &text);
    QString placeholder() const;
    // Lignes choisies (première colonne).
    QModelIndexList selectedRows() const;

Q_SIGNALS:
    void upRequested();
    void refreshRequested();
    void pathEntered(const QString &path);
    void activated(const QModelIndex &index);   // double clic, Entrée
    void renameRequested();
    void removeRequested();
    void menuRequested(const QPoint &globalPos);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QHBoxLayout *m_header;   // enfants Qt
    QLineEdit *m_pathEdit;
    QTreeView *m_view;
    QLabel *m_placeholder;
    QString m_path;
};
