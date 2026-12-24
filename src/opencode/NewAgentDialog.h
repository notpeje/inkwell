#pragma once

// Nouvel agent : son nom, et où il existe (partout, ou dans le projet ouvert).

#include <QDialog>

class QComboBox;
class QLineEdit;

class NewAgentDialog : public QDialog
{
    Q_OBJECT

public:
    // project : nom du projet ouvert ; vide : l'agent est global.
    explicit NewAgentDialog(const QString &project, QWidget *parent = nullptr);

    QString name() const;
    bool inProject() const;
    // Lettres, chiffres, « - », « _ » et « . » : le nom sert aussi à appeler l'agent.
    static bool isValidName(const QString &name);
    // Fichier de départ : rien hors du dossier, aucun autre agent appelé.
    static QByteArray content(const QString &name);

private:
    QLineEdit *m_name;   // enfants Qt
    QComboBox *m_place;
};
