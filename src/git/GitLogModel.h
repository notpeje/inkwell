#pragma once

// Modèle du graphe Git : un commit par ligne, colonnes description (graphe, références,
// sujet), auteur, date, commit court. Le placement des voies (GitGraphLayout) est
// recalculé à chaque nouvel historique et lu par GitGraphDelegate au dessin.

#include "git/GitGraphLayout.h"
#include "git/GitLog.h"

#include <QAbstractTableModel>

class GitLogModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column { DescriptionColumn, AuthorColumn, DateColumn, OidColumn, ColumnCount };
    enum Role { OidRole = Qt::UserRole + 1 };

    explicit GitLogModel(QObject *parent = nullptr);

    void setCommits(const QList<GitLog::Commit> &commits);
    const QList<GitLog::Commit> &commits() const { return m_commits; }
    const GitLog::Commit &commit(int row) const { return m_commits.at(row); }
    const GitGraphLayout::Row &layoutRow(int row) const { return m_rows.at(row); }
    int graphWidth() const { return m_graphWidth; }
    // Ligne du commit (oid complet), -1 s'il n'est pas dans la liste.
    int rowOf(const QString &oid) const;

    // « 2026-12-13 14:05 », heure locale.
    static QString formatTime(qint64 secs);

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    QList<GitLog::Commit> m_commits;
    QList<GitGraphLayout::Row> m_rows;
    int m_graphWidth = 0;
};
