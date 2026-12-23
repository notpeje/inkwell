#pragma once

// Fabrique le message envoyé (MIME) à partir du brouillon. Pur, à part la lecture des pièces
// jointes. Aucun champ saisi ne peut ajouter d'en-tête : retours à la ligne retirés.

#include "mail/MimeMessage.h"

#include <QStringList>

struct MailDraft
{
    QString to, cc, bcc;      // champs saisis
    QString subject;
    QString text;
    QStringList attachments;  // chemins
    QByteArray inReplyTo;     // Message-ID du message auquel on répond
    QByteArray references;

    bool operator==(const MailDraft &) const = default;
};

namespace MailBuilder {

struct Result
{
    QByteArray data;
    QStringList recipients;   // enveloppe, copies cachées comprises
    QString error;            // non vide : rien à envoyer
};

Result build(const MailDraft &draft, const MailAddress &from, const QDateTime &date = QDateTime::currentDateTime());
// Brouillon de réponse : destinataires, « Re: », texte cité. ownAddress n'est pas destinataire.
MailDraft reply(const MimeMessage &message, bool all, const QString &ownAddress);
// En-tête encodé si besoin (RFC 2047), lignes courtes.
QByteArray encodeHeader(const QString &text);

} // namespace MailBuilder
