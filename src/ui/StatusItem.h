#pragma once

// Élément de la barre d'état : texte réduit, couleur estompée (à mi-chemin entre le texte
// et le fond, recalculée au changement de thème). Cliquable au besoin : curseur main,
// fond léger au survol, signal clicked().

#include <QLabel>

class StatusItem : public QLabel
{
    Q_OBJECT

public:
    explicit StatusItem(QWidget *parent = nullptr);

    void setClickable(bool clickable);
    bool isClickable() const { return m_clickable; }

    // Couleur estompée pour la palette de l'application courante.
    static QColor mutedColor();

Q_SIGNALS:
    void clicked();

protected:
    void changeEvent(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void updateColor();

    bool m_clickable = false;
    bool m_updatingColor = false;
};
