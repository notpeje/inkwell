#include "ui/NoticeBar.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>

NoticeBar::NoticeBar(QWidget *parent)
    : QFrame(parent)
    , m_label(new QLabel(this))
    , m_primary(new QPushButton(this))
    , m_secondary(new QPushButton(this))
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->addWidget(m_label, 1);
    layout->addWidget(m_primary);
    layout->addWidget(m_secondary);
    m_label->setWordWrap(true);
    m_label->setTextFormat(Qt::PlainText);
    // Les boutons ne prennent pas le focus : il reste dans l'éditeur.
    m_primary->setFocusPolicy(Qt::NoFocus);
    m_secondary->setFocusPolicy(Qt::NoFocus);
    hide();
}

void NoticeBar::setText(const QString &text)
{
    m_label->setText(text);
}

QString NoticeBar::text() const
{
    return m_label->text();
}

void NoticeBar::paintEvent(QPaintEvent *event)
{
    // Fond de la fenêtre teinté d'orangé : lisible dans les thèmes sombre et clair,
    // recalculé à chaque dessin (suit un changement de thème).
    const QColor base = palette().color(QPalette::Window);
    const QColor accent(230, 150, 30);
    constexpr double mix = 0.22;
    const QColor tint = QColor::fromRgbF(float(base.redF() * (1 - mix) + accent.redF() * mix),
                                         float(base.greenF() * (1 - mix) + accent.greenF() * mix),
                                         float(base.blueF() * (1 - mix) + accent.blueF() * mix));
    QPainter painter(this);
    painter.fillRect(rect(), tint);
    QFrame::paintEvent(event);
}
