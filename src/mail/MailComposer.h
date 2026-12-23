#pragma once

// Rédaction d'un message : destinataires, objet, texte, pièces jointes.

#include "mail/MailBuilder.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

class MailComposer : public QWidget
{
    Q_OBJECT

public:
    explicit MailComposer(QWidget *parent = nullptr);

    void setDraft(const MailDraft &draft);
    MailDraft draft() const;
    // Quelque chose a été écrit depuis setDraft.
    bool isModified() const;
    // Pendant l'envoi : rien n'est modifiable.
    void setSending(bool sending);
    void addAttachments(const QStringList &files);

Q_SIGNALS:
    void sendRequested();
    void discardRequested();

private:
    void showAttachments();

    QLineEdit *m_to;   // enfants Qt
    QLineEdit *m_cc;
    QLineEdit *m_bcc;
    QLineEdit *m_subject;
    QPlainTextEdit *m_text;
    QLabel *m_files;
    QPushButton *m_clearFiles;
    QPushButton *m_send;
    MailDraft m_initial;
    QStringList m_attachments;
};
