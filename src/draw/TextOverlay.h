#pragma once

// Saisie d'un texte par-dessus la feuille, avec la police et la taille du rendu final.
// Échap, ctrl-entrée ou un clic ailleurs terminent la saisie.

#include <QTextEdit>

class TextOverlay : public QTextEdit
{
    Q_OBJECT

public:
    explicit TextOverlay(QWidget *parent);

    // anchor : coin haut gauche du texte, ou son centre si centred.
    void start(const QString &text, QPointF anchor, double pixelSize, const QColor &color, bool centred);

Q_SIGNALS:
    void finished();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void insertFromMimeData(const QMimeData *source) override;

private:
    void fit();

    QPointF m_anchor;
    double m_pixelSize = 20;
    bool m_centred = false;
};
