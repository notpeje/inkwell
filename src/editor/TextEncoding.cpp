#include "editor/TextEncoding.h"

#include <QStringDecoder>

#include <algorithm>
#include <array>

namespace {

// Windows-1252, octets 0x80 à 0x9F ; 0 : octet sans caractère. Le reste est du Latin-1.
constexpr std::array<char16_t, 32> Cp1252 = {
    0x20AC, 0,      0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, 0,      0x017D, 0,      0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0,      0x017E, 0x0178};

bool isC1(uchar c)
{
    return c >= 0x80 && c <= 0x9F;
}

} // namespace

TextEncoding::Decoded TextEncoding::decode(const QByteArray &data)
{
    Decoded result;
    // Le décodeur retire le BOM initial ; il est remis à l'enregistrement. Sans état : une
    // suite incomplète en fin de fichier est une erreur, pas une attente de la suite.
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
    result.text = decoder(data);
    result.bom = data.startsWith("\xEF\xBB\xBF");
    // Octet nul : binaire (ou UTF-16), même en UTF-8 valide ; Scintilla couperait le texte là.
    if (data.contains('\0')) {
        result.invalid = true;
        return result;
    }
    if (!decoder.hasError())
        return result;

    const bool c1 = std::any_of(data.cbegin(), data.cend(), [](char c) { return isC1(uchar(c)); });
    const bool undefined = std::any_of(data.cbegin(), data.cend(), [](char c) {
        return isC1(uchar(c)) && Cp1252[uchar(c) - 0x80] == 0;
    });
    if (result.bom || undefined) {
        result.invalid = true;
        return result;
    }
    result.encoding = c1 ? Id::Windows1252 : Id::Latin1;
    result.text = QString::fromLatin1(data);
    if (c1) {
        for (QChar &c : result.text) {
            if (c.unicode() >= 0x80 && c.unicode() <= 0x9F)
                c = QChar(Cp1252[c.unicode() - 0x80]);
        }
    }
    return result;
}

std::optional<QByteArray> TextEncoding::encode(const QString &text, Id encoding, bool bom, qsizetype *failedAt)
{
    if (encoding == Id::Utf8)
        return (bom ? QByteArray("\xEF\xBB\xBF") : QByteArray()) + text.toUtf8();
    QByteArray data;
    data.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        const char16_t c = text.at(i).unicode();
        if (c < 0x80 || (c >= 0xA0 && c <= 0xFF)) {
            data += char(c);
            continue;
        }
        const auto *it = encoding == Id::Windows1252 ? std::find(Cp1252.begin(), Cp1252.end(), c) : Cp1252.end();
        if (it == Cp1252.end()) {
            if (failedAt)
                *failedAt = i;
            return std::nullopt;
        }
        data += char(0x80 + (it - Cp1252.begin()));
    }
    return data;
}

QString TextEncoding::name(Id encoding)
{
    switch (encoding) {
    case Id::Latin1: return QStringLiteral("Latin-1");
    case Id::Windows1252: return QStringLiteral("Windows-1252");
    case Id::Utf8: break;
    }
    return QStringLiteral("UTF-8");
}

QString TextEncoding::key(Id encoding)
{
    return name(encoding).toLower();
}

TextEncoding::Id TextEncoding::fromKey(const QString &key)
{
    for (Id id : {Id::Latin1, Id::Windows1252}) {
        if (TextEncoding::key(id) == key)
            return id;
    }
    return Id::Utf8;
}
