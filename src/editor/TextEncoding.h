#pragma once

// Encodage des fichiers texte : UTF-8 (avec ou sans BOM), Latin-1 ou Windows-1252.
//
// decode ne perd jamais rien en silence : un contenu qui n'est pas de l'UTF-8 valide est lu
// en Latin-1 ou en Windows-1252, dont chaque octet a un caractère ; sinon (octet nul, octet
// sans caractère), c'est un fichier binaire ou inconnu, rendu avec invalid vrai.

#include <QByteArray>
#include <QString>

#include <optional>

class TextEncoding
{
public:
    enum class Id { Utf8, Latin1, Windows1252 };

    struct Decoded
    {
        QString text;
        Id encoding = Id::Utf8;
        bool bom = false;       // BOM UTF-8, retiré du texte
        bool invalid = false;   // octets remplacés par U+FFFD : texte à ne pas réécrire
    };

    static Decoded decode(const QByteArray &data);
    // Octets du texte ; nullopt si un caractère n'existe pas dans l'encodage (sa position
    // dans *failedAt). bom : seulement pour l'UTF-8.
    static std::optional<QByteArray> encode(const QString &text, Id encoding, bool bom = false,
                                            qsizetype *failedAt = nullptr);
    static QString name(Id encoding);
    // Identifiant stable (copies de secours) ; inconnu : UTF-8.
    static QString key(Id encoding);
    static Id fromKey(const QString &key);
};
