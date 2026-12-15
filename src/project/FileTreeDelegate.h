#pragma once

// Dessin d'une ligne de l'arborescence, volontairement calme : noms estompés, seul le fichier
// de l'onglet courant est en pleine couleur. L'état Git (Qt::ForegroundRole du modèle, posé
// par GitStatusProxy) est un point à droite ; un fichier ignoré a seulement un nom plus pâle.

#include <QStyledItemDelegate>

class GitStatusProxy;

class FileTreeDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    // status : modèle de la vue, non propriétaire.
    explicit FileTreeDelegate(const GitStatusProxy *status, QObject *parent = nullptr);

    void setCurrentFile(const QString &path) { m_currentFile = path; }
    QString currentFile() const { return m_currentFile; }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;

protected:
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override;

private:
    const GitStatusProxy *m_status;
    QString m_currentFile;
};
