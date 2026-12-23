#pragma once

// Icône d'une appli dans la barre de gauche (AppBar) : dessinée, sans police ni thème
// d'icônes ; accent et fond sur l'appli affichée, pastille au besoin.

#include <QAbstractButton>

class AppButton : public QAbstractButton
{
    Q_OBJECT

public:
    enum class Icon { Code, Notebook, Transfer, Mail };

    AppButton(Icon icon, const QString &name, QWidget *parent = nullptr);

    Icon icon() const { return m_icon; }
    void setBadge(int count);
    int badge() const { return m_badge; }
    QSize sizeHint() const override { return {40, 40}; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void drawIcon(QPainter &painter, const QPointF &center) const;

    Icon m_icon;
    int m_badge = 0;
};
