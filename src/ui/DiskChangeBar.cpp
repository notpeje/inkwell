#include "ui/DiskChangeBar.h"

#include <QPushButton>

DiskChangeBar::DiskChangeBar(QWidget *parent)
    : NoticeBar(parent)
{
    connect(primaryButton(), &QPushButton::clicked, this, &DiskChangeBar::onPrimary);
    connect(secondaryButton(), &QPushButton::clicked, this, &DiskChangeBar::onSecondary);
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

void DiskChangeBar::refresh()
{
    const auto state = m_editor ? m_editor->diskState() : EditorTab::DiskState::Synced;
    if (state == EditorTab::DiskState::Synced) {
        hide();
        return;
    }
    const QString name = m_editor->displayName();
    if (state == EditorTab::DiskState::Changed) {
        setText(tr("« %1 » a changé sur le disque, et a aussi des modifications ici.").arg(name));
        primaryButton()->setText(tr("Recharger"));
        primaryButton()->setToolTip(tr("Lire la version du disque (ctrl-z rend la vôtre)"));
        secondaryButton()->setText(tr("Garder la mienne"));
        secondaryButton()->setToolTip(tr("Garder le texte de l'éditeur ; l'enregistrer écrasera celui du disque"));
    } else {
        setText(tr("« %1 » a été supprimé du disque.").arg(name));
        primaryButton()->setText(tr("Enregistrer"));
        primaryButton()->setToolTip(tr("Recréer le fichier avec le texte de l'éditeur"));
        secondaryButton()->setText(tr("Fermer"));
        secondaryButton()->setToolTip(tr("Fermer l'onglet"));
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
