#pragma once

// Petit bouton d'en-tête de page (fermer, relire) : symbole dessiné, fond au survol.

#include <QAbstractButton>

class PanelButton : public QAbstractButton
{
    Q_OBJECT

public:
    enum class Glyph { Close, Refresh, Up };

    PanelButton(Glyph glyph, const QString &toolTip, QWidget *parent = nullptr);

    Glyph glyph() const { return m_glyph; }
    QSize sizeHint() const override { return {28, 28}; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    Glyph m_glyph;
};
