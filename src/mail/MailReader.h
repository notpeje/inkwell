#pragma once

// Message ouvert : sujet, expéditeur, texte brut, pièces jointes à enregistrer, boutons.

#include "mail/MimeMessage.h"

#include <QWidget>

class DetailHeader;
class QLabel;
class QPlainTextEdit;
class QPushButton;

class MailReader : public QWidget
{
    Q_OBJECT

public:
    explicit MailReader(QWidget *parent = nullptr);

    void showMessage(const MimeMessage &message);
    // Aucun message : texte à la place (accueil, attente, erreur).
    void showNotice(const QString &text);
    bool hasMessage() const { return m_hasMessage; }
    const MimeMessage &message() const { return m_message; }
    QString text() const;
    QString notice() const;

Q_SIGNALS:
    void replyRequested(bool all);
    void unreadRequested();
    void deleteRequested();
    void errorOccurred(const QString &title, const QString &message);

private:
    void saveAttachment(int index);

    QWidget *m_content;   // enfants Qt
    QLabel *m_notice;
    DetailHeader *m_header;
    QPushButton *m_replyAll;
    QPushButton *m_attachments;
    QPlainTextEdit *m_text;
    MimeMessage m_message;
    bool m_hasMessage = false;
};
