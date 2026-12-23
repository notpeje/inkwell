#pragma once

// Un message reçu (RFC 5322, MIME) : en-têtes décodés, texte lisible, pièces jointes. Pur.
//
// Le contenu vient d'inconnus : le HTML est converti en texte (rien n'est chargé ni exécuté,
// l'adresse réelle de chaque lien est montrée), l'imbrication et le nombre de parties sont
// bornés, et les noms de pièces jointes ramenés à un nom de fichier simple.

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>

struct MailAddress
{
    QString name;
    QString email;

    // « Nom <adresse> », ou l'adresse seule.
    QString display() const;
    // Liste d'un en-tête (To, Cc…) ou d'un champ saisi, virgules ou points-virgules.
    static QList<MailAddress> parseList(const QByteArray &header);
    // Adresse utilisable dans une enveloppe SMTP.
    static bool isValid(const QString &email);
};

struct MailAttachment
{
    QString name;
    QByteArray data;
};

struct MimeMessage
{
    QString subject;
    QList<MailAddress> from, to, cc, replyTo;
    QDateTime date;
    QByteArray messageId, references;
    QString text;
    QList<MailAttachment> attachments;

    static MimeMessage parse(const QByteArray &raw);

    // Valeur d'un en-tête (première occurrence), lignes repliées rejointes ; non décodée.
    static QByteArray header(const QByteArray &headers, const char *name);
    // Mots encodés « =?utf-8?Q?…?= » en clair.
    static QString decodeHeader(const QByteArray &value);
    // Objet, prêt à afficher : longueur bornée.
    static QString decodeSubject(const QByteArray &headers);
    static QString htmlToText(const QString &html);
    // Date d'un en-tête, commentaires « (CET) » retirés ; invalide si illisible.
    static QDateTime parseDate(const QByteArray &value);
    static QString decodeText(const QByteArray &data, const QByteArray &charset);
    static QString safeFileName(const QString &name);
};
