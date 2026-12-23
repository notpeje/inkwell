#pragma once

// La boîte mail (section « mail » de config.json) : IMAP pour lire, SMTP pour envoyer.

#include <QString>

struct MailSettings
{
    // None : sans chiffrement, accepté seulement vers cette machine (relais local, tests).
    enum class Security { Ssl, StartTls, None };

    QString name;       // nom affiché chez le destinataire
    QString address;
    QString user;       // vide : l'adresse
    QString password;
    QString imapHost;
    int imapPort = 993;
    Security imapSecurity = Security::Ssl;
    QString smtpHost;
    int smtpPort = 465;
    Security smtpSecurity = Security::Ssl;

    QString login() const { return user.isEmpty() ? address : user; }
    bool canRead() const { return !imapHost.isEmpty() && !login().isEmpty(); }
    bool canSend() const { return !smtpHost.isEmpty() && !address.isEmpty(); }

    bool operator==(const MailSettings &) const = default;
};
