#pragma once

// Modification d'une tâche sur sa ligne : tag puis texte, côte à côte. Tab passe de l'un à
// l'autre ; entrée valide, échap annule, cliquer ailleurs valide.
//
// Gère seul ses touches et sa sortie (TodoDelegate laisse de côté son filtre habituel, qui
// fermerait l'éditeur au premier tab et ne voit pas le focus quitter ses deux champs).

#include <QWidget>

class QLineEdit;

class TodoEditor : public QWidget
{
    Q_OBJECT

public:
    explicit TodoEditor(QWidget *parent = nullptr);

    QLineEdit *tagField() const { return m_tag; }
    QLineEdit *textField() const { return m_text; }
    void setTagWidth(int width);
    // Termine une seule fois : commit vrai pour garder la saisie.
    void finish(bool commit);

Q_SIGNALS:
    void finished(bool commit);

protected:
    bool focusNextPrevChild(bool next) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    QLineEdit *m_tag;
    QLineEdit *m_text;
    bool m_finished = false;
};
