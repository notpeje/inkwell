#pragma once

// Colonne de gauche de l'appli « Agents » : ce que le catalogue a trouvé, par groupe
// (« Partout », « Seulement dans <projet> », « Réglages »), chefs en premier. Elle ne fait
// qu'émettre des demandes.

#include "opencode/AgentCatalog.h"

#include <QHash>
#include <QTreeWidget>

class AgentTree : public QTreeWidget
{
    Q_OBJECT

public:
    explicit AgentTree(QWidget *parent = nullptr);

    void setEntries(const QList<AgentCatalog::Entry> &entries);
    // Fichier de l'onglet courant.
    void setCurrentPath(const QString &path);
    // Nombre d'exécutions en cours, par fichier.
    void setRunning(const QHash<QString, int> &running);

Q_SIGNALS:
    void opened(const QString &path);
    void renameRequested(const QString &path);
    void trashRequested(const QString &path);

protected:
    void changeEvent(QEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
    QTreeWidgetItem *group(const QString &title);
    static QIcon glyph(bool chief, const QColor &color, qreal ratio);

    QHash<QString, QTreeWidgetItem *> m_items;   // par chemin
    QList<AgentCatalog::Entry> m_entries;
    QHash<QString, int> m_running;
    QString m_current;
};
