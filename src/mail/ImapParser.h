#pragma once

// Lecture des réponses IMAP (RFC 3501) : atomes, chaînes, littéraux {n}, listes. Pur.

#include <QByteArray>
#include <QList>
#include <QString>

struct ImapValue
{
    enum class Type { Nil, Atom, String, List };

    Type type = Type::Nil;
    QByteArray text;          // atome (« \\Seen », « BODY[] ») ou contenu de la chaîne
    QList<ImapValue> items;   // liste

    bool isAtom(const char *name) const;   // sans tenir compte de la casse
    // Valeur qui suit cet atome dans une liste « nom valeur nom valeur… ».
    ImapValue after(const char *name) const;
};

namespace ImapParser {

// Taille de la première réponse complète du tampon, littéraux et fin de ligne compris ;
// 0 : il en manque, *needed octets au total au moins. -1 : réponse refusée (démesurée).
// *from : début de la ligne inachevée, pour reprendre là quand la suite arrive ; 0 au départ.
qsizetype responseSize(const QByteArray &buffer, qsizetype *needed = nullptr, qsizetype *from = nullptr);
// Éléments d'une réponse complète, sans la fin de ligne.
QList<ImapValue> parse(const QByteArray &response);
// Chaîne entre guillemets, ou rien si elle demande un littéral (accents, retours à la ligne).
QByteArray quoted(const QByteArray &text);
// Nom de dossier (UTF-7 modifié) en clair ; rendu tel quel s'il est mal formé.
QString decodeFolder(const QByteArray &name);

} // namespace ImapParser
