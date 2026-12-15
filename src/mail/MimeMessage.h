#pragma once

// Lecture d'un message (RFC 5322 et MIME), sans réseau : en-têtes décodés, texte lisible,
// noms des pièces jointes. Le texte brut est préféré ; un message seulement en HTML est
// converti en texte, donc jamais interprété à l'affichage (ni image distante, ni script,
// ni lien). Un message vient de n'importe qui : profondeur et nombre de parties bornés.

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QStringList>

struct MimeMessage
{
    static constexpr int MaxDepth = 10;                   // parties imbriquées
    static constexpr int MaxParts = 500;
    static constexpr qsizetype MaxHtml = 512 * 1024;      // HTML converti au plus

    QString from, to, subject;
    QDateTime date;          // invalide si absente ou illisible
    QString text;
    bool fromHtml = false;   // texte tiré du HTML
    QStringList attachments; // noms (type entre parenthèses s'il n'y en a pas)

    static MimeMessage parse(const QByteArray &raw);

    // Valeur d'en-tête décodée (« =?utf-8?Q?…?= », octets bruts), sur une ligne, sans
    // caractère de contrôle ni de changement de sens d'écriture.
    static QString decodeHeader(const QByteArray &value);
    static QDateTime parseDate(const QByteArray &value);
    // Texte d'un jeu de caractères donné ; inconnu ou vide : UTF-8 si valide, sinon Latin-1.
    static QString decodeText(const QByteArray &bytes, const QByteArray &charset);
};
