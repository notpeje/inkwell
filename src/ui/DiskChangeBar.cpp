#include "ui/DiskChangeBar.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>

DiskChangeBar::DiskChangeBar(QWidget *parent)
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
    // Les boutons ne prennent pas le focus : il reste dans l'éditeur.
    m_primary->setFocusPolicy(Qt::NoFocus);
    m_secondary->setFocusPolicy(Qt::NoFocus);
    connect(m_primary, &QPushButton::clicked, this, &DiskChangeBar::onPrimary);
    connect(m_secondary, &QPushButton::clicked, this, &DiskChangeBar::onSecondary);
    hide();
}

void DiskChangeBar::setEditor(EditorTab *editor)
{
    if (editor == m_editor)
        return;
    disconnect(m_stateConnection);
    m_editor = editor;
    if (editor)
        m_stateConnection = connect(editor, &EditorTab::diskStateChanged, this, &DiskChangeBar::refresh);
    refresh();
}

QString DiskChangeBar::text() const
{
    return m_label->text();
}

void DiskChangeBar::refresh()
{
    const auto state = m_editor ? m_editor->diskState() : EditorTab::DiskState::Synced;
    if (state == EditorTab::DiskState::Synced) {
        hide();
        return;
    }
    const QString name = m_editor->displayName();
    if (state == EditorTab::DiskState::Changed) {
        m_label->setText(tr("« %1 » a changé sur le disque, et a aussi des modifications ici.").arg(name));
        m_primary->setText(tr("Recharger"));
        m_primary->setToolTip(tr("Lire la version du disque (ctrl-z rend la vôtre)"));
        m_secondary->setText(tr("Garder la mienne"));
        m_secondary->setToolTip(tr("Garder le texte de l'éditeur ; l'enregistrer écrasera celui du disque"));
    } else {
        m_label->setText(tr("« %1 » a été supprimé du disque.").arg(name));
        m_primary->setText(tr("Enregistrer"));
        m_primary->setToolTip(tr("Recréer le fichier avec le texte de l'éditeur"));
        m_secondary->setText(tr("Fermer"));
        m_secondary->setToolTip(tr("Fermer l'onglet"));
    }
    show();
}

void DiskChangeBar::onPrimary()
{
    if (!m_editor)
        return;
    if (m_editor->diskState() == EditorTab::DiskState::Changed)
        Q_EMIT reloadRequested(m_editor);
    else if (m_editor->diskState() == EditorTab::DiskState::Removed)
        Q_EMIT saveRequested(m_editor);
}

void DiskChangeBar::onSecondary()
{
    if (!m_editor)
        return;
    if (m_editor->diskState() == EditorTab::DiskState::Changed)
        Q_EMIT keepRequested(m_editor);
    else if (m_editor->diskState() == EditorTab::DiskState::Removed)
        Q_EMIT closeRequested(m_editor);
}

void DiskChangeBar::paintEvent(QPaintEvent *event)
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
