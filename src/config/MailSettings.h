#pragma once

// Réglages de la boîte mail (IMAP, lecture seule) lus dans la section « mail » de
// config.json. Les valeurs ci-dessous sont les défauts.

#include <QString>

struct MailSettings
{
    QString host;       // serveur IMAP ; vide : mails désactivés
    int port = 993;
    QString user;
    QString password;   // en clair dans config.json ; jamais dans un message
    // « tls » (chiffré dès la connexion) ou « none », accepté seulement vers cette machine
    // (passerelle locale, tunnel).
    QString security = QStringLiteral("tls");

    bool isConfigured() const { return !host.isEmpty() && !user.isEmpty() && !password.isEmpty(); }

    bool operator==(const MailSettings &) const = default;
};
