#pragma once

// En-tête commun aux pages de droite (résultats, graphe Git, réponse de l'IA) : titre
// en gras, résumé estompé dessous, boutons à droite, « fermer » en dernier. Les textes
// viennent du projet ou d'un serveur : toujours du texte brut.

#include <QWidget>

class PanelButton;
class QHBoxLayout;
class QLabel;

class PanelHeader : public QWidget
{
    Q_OBJECT

public:
    explicit PanelHeader(const QString &closeToolTip, QWidget *parent = nullptr);

    void setTitle(const QString &title);
    QString title() const;
    void setSummary(const QString &summary);
    QString summary() const;
    // Ajoute un bouton ou un champ avant « fermer ».
    void addWidget(QWidget *widget);
    void setClosable(bool closable);   // bouton « fermer » montré ou non

Q_SIGNALS:
    void closeRequested();

private:
    QHBoxLayout *m_layout;   // enfants Qt
    QLabel *m_title;
    QLabel *m_summary;
    PanelButton *m_close;
};
