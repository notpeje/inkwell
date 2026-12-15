#pragma once

// Structures partagées par le client IMAP et la page des mails.

#include <QByteArray>
#include <QDateTime>
#include <QString>

struct MailFolder
{
    QByteArray rawName;       // nom envoyé au serveur (UTF-7 modifié)
    QString name;             // nom affiché (« Envoyés »)
    bool selectable = true;   // false : simple conteneur de sous-dossiers

    bool operator==(const MailFolder &) const = default;
};

struct MailHeader
{
    quint32 uid = 0;
    QString from;      // « Nom <adresse> », décodé
    QString subject;
    QDateTime date;    // invalide si absente ou illisible
    bool seen = false;

    bool operator==(const MailHeader &) const = default;
};
