#pragma once

// Messages d'un dossier, du plus récent au plus ancien, avec un filtre sur l'expéditeur et
// le sujet.

#include "mail/ImapClient.h"

#include <QAbstractListModel>

class MailListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role { WhoRole = Qt::UserRole, SubjectRole, DateRole, SeenRole, AnsweredRole };

    using QAbstractListModel::QAbstractListModel;

    // showRecipient : dossier des envoyés, le destinataire dit plus que l'expéditeur.
    void setMessages(const QList<MailSummary> &messages, bool showRecipient);
    void setFilter(const QString &text);
    const MailSummary &message(int row) const { return m_messages.at(m_rows.at(row)); }
    int rowOf(quint32 uid) const;   // -1 : absent ou filtré
    void setSeen(quint32 uid, bool seen);
    void setAnswered(quint32 uid);
    void remove(quint32 uid);
    int unreadCount() const;
    int totalCount() const { return static_cast<int>(m_messages.size()); }

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;

private:
    void rebuild();
    MailSummary *find(quint32 uid);

    QList<MailSummary> m_messages;
    QList<int> m_rows;   // indices montrés
    QString m_filter;
    bool m_showRecipient = false;
};
