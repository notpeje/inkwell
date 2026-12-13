#pragma once

// Bandeau au-dessus des éditeurs quand le fichier courant a changé sur le disque alors
// qu'il a des modifications dans Inkwell, ou qu'il a été supprimé. Il suit l'éditeur
// courant et se cache tout seul quand l'état redevient normal.
//
// Le bandeau ne fait rien lui-même : il émet des demandes, que FileSyncController exécute.

#include "editor/EditorTab.h"

#include <QFrame>
#include <QMetaObject>
#include <QPointer>

class QLabel;
class QPushButton;

class DiskChangeBar : public QFrame
{
    Q_OBJECT

public:
    explicit DiskChangeBar(QWidget *parent = nullptr);

    // Éditeur dont l'état est montré (l'onglet courant) ; nullptr : aucun.
    void setEditor(EditorTab *editor);
    EditorTab *editor() const { return m_editor; }

    // Texte affiché et boutons (pour les tests).
    QString text() const;
    QPushButton *primaryButton() const { return m_primary; }
    QPushButton *secondaryButton() const { return m_secondary; }

Q_SIGNALS:
    // Changé sur le disque : relire le fichier (modifications perdues, annulable),
    // ou garder la version de l'éditeur.
    void reloadRequested(EditorTab *editor);
    void keepRequested(EditorTab *editor);
    // Supprimé : enregistrer (recrée le fichier), ou fermer l'onglet.
    void saveRequested(EditorTab *editor);
    void closeRequested(EditorTab *editor);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void refresh();
    void onPrimary();
    void onSecondary();

    QPointer<EditorTab> m_editor;
    QMetaObject::Connection m_stateConnection;
    QLabel *m_label;
    QPushButton *m_primary;
    QPushButton *m_secondary;
};
