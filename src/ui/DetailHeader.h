#pragma once

// Au-dessus du détail d'une ligne choisie (commit, mail) : sujet en gras, puis une ou
// plusieurs lignes estompées. Texte brut, sélectionnable ; masqué quand il est vide.

#include <QWidget>

class QLabel;

class DetailHeader : public QWidget
{
    Q_OBJECT

public:
    explicit DetailHeader(QWidget *parent = nullptr);

    void setTexts(const QString &subject, const QString &details);
    void clear() { setTexts({}, {}); }
    QString subject() const;
    QString details() const;

private:
    QLabel *m_subject;   // enfants Qt
    QLabel *m_details;
};
