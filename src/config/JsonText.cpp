#include "config/JsonText.h"

namespace JsonText {

QByteArray stripComments(const QByteArray &json)
{
    QByteArray out = json;
    const qsizetype n = out.size();
    bool inString = false;
    for (qsizetype i = 0; i < n; ++i) {
        const char c = out[i];
        if (inString) {
            if (c == '\\')
                ++i;                       // caractère échappé, y compris \"
            else if (c == '"')
                inString = false;
        } else if (c == '"') {
            inString = true;
        } else if (c == '/' && i + 1 < n && out[i + 1] == '/') {
            while (i < n && out[i] != '\n')
                out[i++] = ' ';
        } else if (c == '/' && i + 1 < n && out[i + 1] == '*') {
            out[i] = out[i + 1] = ' ';
            i += 2;
            while (i < n && !(out[i] == '*' && i + 1 < n && out[i + 1] == '/')) {
                if (out[i] != '\n')
                    out[i] = ' ';
                ++i;
            }
            if (i < n) {                   // « */ » trouvé ; sinon le JSON restera invalide
                out[i] = out[i + 1] = ' ';
                ++i;
            }
        }
    }
    return out;
}

Span rootValue(const QByteArray &json, const QByteArray &key)
{
    Span found;
    int depth = 0;
    bool wanted = false;   // la valeur qui vient est celle de la clé
    qsizetype nested = -1; // début de la valeur cherchée, si c'est un objet ou une liste
    for (qsizetype i = 0; i < json.size(); ++i) {
        const char c = json[i];
        if (c == '"') {
            const qsizetype start = i++;
            while (i < json.size() && json[i] != '"')
                i += json[i] == '\\' ? 2 : 1;
            qsizetype next = i + 1;
            while (next < json.size() && QByteArrayView(" \t\r\n").contains(json[next]))
                ++next;
            const bool isKey = next < json.size() && json[next] == ':';
            if (wanted)
                found = {start, i + 1 - start};
            wanted = depth == 1 && isKey && json.mid(start + 1, i - start - 1) == key;
            if (isKey)
                i = next;
        } else if (c == '{' || c == '[') {
            if (wanted)
                nested = i;
            ++depth;
            wanted = false;
        } else if (c == '}' || c == ']') {
            --depth;
            wanted = false;
            if (depth == 1 && nested >= 0) {
                found = {nested, i + 1 - nested};
                nested = -1;
            }
        } else if (wanted && !QByteArrayView(" \t\r\n").contains(c)) {
            // Ni texte ni objet (nombre, true, null…) : jusqu'au séparateur.
            const qsizetype start = i;
            while (i < json.size() && !QByteArrayView(" \t\r\n,}").contains(json[i]))
                ++i;
            found = {start, i - start};
            wanted = false;
            --i;
        }
    }
    return found;
}

} // namespace JsonText
