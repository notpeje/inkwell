#pragma once

// Modèle de la liste des messages : expéditeur (sans l'adresse si un nom est donné), sujet,
// date. Non lus en gras ; infobulle avec l'expéditeur complet.

#include "mail/MailTypes.h"

#include <QAbstractTableModel>

class MailListModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column { FromColumn, SubjectColumn, DateColumn, ColumnCount };
    enum Role {
        UidRole = Qt::UserRole + 1,
        SeenRole,   // bool : déjà lu
        TimeRole,   // QDateTime ; invalide si absente
    };

    explicit MailListModel(QObject *parent = nullptr);

    void setMessages(const QList<MailHeader> &messages);
    const QList<MailHeader> &messages() const { return m_messages; }
    // Ligne du message, -1 s'il n'est pas dans la liste.
    int rowOf(quint32 uid) const;

    // « Nom <adresse> » → « Nom » ; l'adresse s'il n'y a pas de nom.
    static QString shortFrom(const QString &from);
    // « 2026-12-13 14:05 », heure locale ; vide si la date est invalide.
    static QString formatDate(const QDateTime &date);

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    QList<MailHeader> m_messages;
};
