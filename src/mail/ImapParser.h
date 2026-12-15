#pragma once

// Analyse des réponses d'un serveur IMAP (RFC 3501), sans réseau : découpage du flux en
// réponses (littéraux {n} compris), valeurs (atomes, chaînes, listes), LIST, FETCH, et noms
// de dossiers en UTF-7 modifié. Toutes les entrées viennent du serveur : tailles et
// profondeur bornées, entrée mal formée ignorée.

#include "mail/MailTypes.h"

#include <QByteArray>
#include <QByteArrayList>
#include <QList>

#include <optional>

struct ImapValue
{
    enum class Type { Atom, String, List };
    Type type = Type::Atom;
    QByteArray text;           // atome ou chaîne
    QList<ImapValue> items;    // liste
};

class ImapParser
{
public:
    static constexpr qsizetype MaxLine = 256 * 1024;          // ligne sans littéral
    static constexpr qsizetype MaxResponse = 8 * 1024 * 1024; // réponse entière
    static constexpr int MaxDepth = 16;                       // listes imbriquées

    struct Fetch {
        quint32 sequence = 0;
        quint32 uid = 0;       // 0 : absent
        QByteArrayList flags;
        std::optional<QByteArray> body;   // contenu de BODY[…]
    };

    // Taille de la première réponse complète du tampon (retour à la ligne final compris) ;
    // 0 s'il manque des données, -1 si une limite est dépassée.
    static qsizetype responseLength(const QByteArray &buffer);
    // Valeurs d'une réponse ; liste vide si elle est trop imbriquée.
    static QList<ImapValue> parse(const QByteArray &response);
    // « * LIST (…) "/" nom » ; rien si ce n'en est pas une.
    static std::optional<MailFolder> parseList(const QList<ImapValue> &values);
    // « * n FETCH (…) » ; rien si ce n'en est pas une.
    static std::optional<Fetch> parseFetch(const QList<ImapValue> &values);
    // Nom de dossier décodé (« Envoy&AOk-s » → « Envoyés ») ; tel quel s'il est mal formé.
    static QString decodeMailboxName(const QByteArray &raw);
    // Chaîne entre guillemets ; rien si elle contient un retour à la ligne ou un octet nul
    // (elle permettrait d'ajouter une commande).
    static std::optional<QByteArray> quote(const QByteArray &text);
};
