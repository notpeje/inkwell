#pragma once

// Différences en lecture seule, colorées comme un diff : graphe Git et page des changements.
// Un clic sur une ligne (sans sélection) demande la ligne correspondante du fichier.

#include "editor/Theme.h"

#include <Qsci/qsciscintilla.h>

class QsciLexerDiff;

class DiffView : public QsciScintilla
{
    Q_OBJECT

public:
    explicit DiffView(QWidget *parent = nullptr);

    void setTheme(const Theme &theme);
    // Même texte : rien ne bouge, sinon retour au début.
    void showText(const QString &text);

    // Ligne (depuis 1) du nouveau fichier pour cette ligne du diff (depuis 0) d'un seul
    // fichier ; 0 : en-tête, avant le premier « @@ ». Ligne supprimée : celle qui la suit.
    static int newLineAt(const QString &diff, int diffLine);

Q_SIGNALS:
    void lineClicked(int newLine);

protected:
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QsciLexerDiff *m_lexer;   // enfant Qt
};
