#pragma once

// Caractères invisibles qui changent le sens d'écriture : « exe.pdf » à l'écran pour « fdp.exe ».
// Les autres caractères de format (liant des emojis…) sont sans danger.

#include <QChar>

inline bool isBidiControl(QChar c)
{
    const char16_t u = c.unicode();
    return u == 0x061C || u == 0x200E || u == 0x200F || (u >= 0x202A && u <= 0x202E) || (u >= 0x2066 && u <= 0x2069);
}
