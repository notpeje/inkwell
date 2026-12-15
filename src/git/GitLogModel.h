#pragma once

// Modèle du graphe Git : un commit par ligne, colonnes description (graphe, références,
// sujet), auteur, date, commit court. Le placement des voies (GitGraphLayout) est
// recalculé à chaque nouvel historique et lu par GitGraphDelegate au dessin.
//
// S'il y a des modifications en cours, une première ligne « Modifications en cours » (sans
// commit, oid vide) est reliée au commit de HEAD, comme dans gitk.

#include "git/GitGraphLayout.h"
#include "git/GitLog.h"

#include <QAbstractTableModel>
#include <QDate>

class GitLogModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column { DescriptionColumn, AuthorColumn, DateColumn, OidColumn, ColumnCount };
    enum Role { OidRole = Qt::UserRole + 1 };

    explicit GitLogModel(QObject *parent = nullptr);

    void setCommits(const QList<GitLog::Commit> &commits);
    // Ligne des modifications en cours : present, et commit de HEAD (vide avant le premier).
    void setWorkingChanges(bool present, const QString &headOid);
    bool hasWorkingChanges() const { return m_working; }
    bool isWorkingRow(int row) const { return m_working && row == 0; }
    const QList<GitLog::Commit> &commits() const { return m_commits; }
    const GitLog::Commit &commit(int row) const { return m_commits.at(row); }
    const GitGraphLayout::Row &layoutRow(int row) const { return m_rows.at(row); }
    int graphWidth() const { return m_graphWidth; }
    // Ligne du commit (oid complet), -1 s'il n'est pas dans la liste.
    int rowOf(const QString &oid) const;

    // « 2026-12-13 14:05 », heure locale.
    static QString formatTime(qint64 secs);
    // Pour une ligne : « 14:05 » le jour même, « 13 déc. » la même année, sinon « 13 déc. 2025 ».
    static QString shortTime(qint64 secs, const QDate &today);

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    void rebuild();

    QList<GitLog::Commit> m_log;       // historique lu
    QList<GitLog::Commit> m_commits;   // lignes affichées : m_log, précédé de la ligne en cours
    bool m_working = false;
    QString m_headOid;
    QList<GitGraphLayout::Row> m_rows;
    int m_graphWidth = 0;
};
