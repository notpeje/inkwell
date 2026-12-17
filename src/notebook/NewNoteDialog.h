#pragma once

// Nouvelle note : son nom, et un modèle. Entrée seule donne une note vide ; haut et bas
// changent de modèle sans quitter le nom.

#include <QDialog>

class QComboBox;
class QLineEdit;

class NewNoteDialog : public QDialog
{
    Q_OBJECT

public:
    explicit NewNoteDialog(const QStringList &templates, QWidget *parent = nullptr);

    QString name() const;
    QString templateName() const;   // vide : note vide
    void setTemplateName(const QString &name);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QLineEdit *m_name;
    QComboBox *m_templates;
};
