#include "mail/ImapParser.h"

#include <QStringDecoder>

namespace {

// Taille du littéral annoncé en fin de ligne (« … {123} », sans le retour à la ligne) ;
// -1 s'il n'y en a pas.
qint64 literalSize(QByteArrayView line)
{
    if (!line.endsWith('}'))
        return -1;
    const qsizetype open = line.lastIndexOf('{');
    if (open < 0)
        return -1;
    bool ok = false;
    const qint64 size = line.sliced(open + 1, line.size() - open - 2).toLongLong(&ok);
    return ok && size >= 0 ? size : -1;
}

bool is(const ImapValue &value, const char *word)
{
    return value.type == ImapValue::Type::Atom && value.text.compare(word, Qt::CaseInsensitive) == 0;
}

} // namespace

qsizetype ImapParser::responseLength(const QByteArray &buffer)
{
    qsizetype pos = 0;
    while (true) {
        const qsizetype end = buffer.indexOf('\n', pos);
        if ((end < 0 ? buffer.size() : end) - pos > MaxLine)
            return -1;
        if (end < 0)
            return 0;
        QByteArrayView line = QByteArrayView(buffer).sliced(pos, end - pos);
        if (line.endsWith('\r'))
            line.chop(1);
        pos = end + 1;
        const qint64 literal = literalSize(line);
        if (literal > MaxResponse || pos + qMax<qint64>(literal, 0) > MaxResponse)
            return -1;
        if (literal < 0)
            return pos;
        pos += literal;
        if (pos > buffer.size())
            return 0;
    }
}

QList<ImapValue> ImapParser::parse(const QByteArray &response)
{
    // Pile des listes ouvertes ; la première est le résultat.
    QList<QList<ImapValue>> stack{{}};
    const qsizetype n = response.size();
    qsizetype i = 0;
    const auto closeList = [&stack] {
        ImapValue list;
        list.type = ImapValue::Type::List;
        list.items = stack.takeLast();
        stack.last().append(list);
    };
    while (i < n) {
        const char c = response[i];
        if (c == ' ' || c == '\r' || c == '\n') {
            ++i;
        } else if (c == '(') {
            if (stack.size() > MaxDepth)
                return {};
            stack.append(QList<ImapValue>());
            ++i;
        } else if (c == ')') {
            if (stack.size() > 1)
                closeList();
            ++i;
        } else if (c == '"') {
            ImapValue value;
            value.type = ImapValue::Type::String;
            for (++i; i < n && response[i] != '"'; ++i) {
                if (response[i] == '\\' && i + 1 < n)
                    ++i;
                value.text += response[i];
            }
            ++i;
            stack.last().append(value);
        } else if (c == '{') {
            const qsizetype end = response.indexOf('\n', i);
            QByteArrayView line = QByteArrayView(response).sliced(i, (end < 0 ? n : end) - i);
            if (line.endsWith('\r'))
                line.chop(1);
            const qint64 size = literalSize(line);
            if (end < 0 || size < 0 || line.lastIndexOf('{') != 0) {
                ++i;   // accolade isolée dans un texte libre
                continue;
            }
            ImapValue value;
            value.type = ImapValue::Type::String;
            value.text = response.mid(end + 1, size);
            stack.last().append(value);
            i = end + 1 + size;
        } else {
            // Atome ; « BODY[HEADER.FIELDS (FROM)]<0> » n'en fait qu'un.
            const qsizetype start = i;
            bool inBrackets = false;
            for (; i < n; ++i) {
                const char a = response[i];
                if (a == '\r' || a == '\n')
                    break;
                if (inBrackets) {
                    inBrackets = a != ']';
                } else if (a == '[') {
                    inBrackets = true;
                } else if (a == ' ' || a == '(' || a == ')' || a == '"') {
                    break;
                }
            }
            ImapValue value;
            value.text = response.mid(start, i - start);
            stack.last().append(value);
        }
    }
    while (stack.size() > 1)
        closeList();
    return stack.first();
}

std::optional<MailFolder> ImapParser::parseList(const QList<ImapValue> &values)
{
    if (values.size() < 5 || !is(values[0], "*") || !is(values[1], "LIST")
        || values[2].type != ImapValue::Type::List || values[4].type == ImapValue::Type::List
        || values[4].text.isEmpty())
        return std::nullopt;
    MailFolder folder;
    folder.rawName = values[4].text;
    folder.name = decodeMailboxName(folder.rawName);
    for (const ImapValue &flag : values[2].items) {
        if (is(flag, "\\Noselect") || is(flag, "\\NonExistent"))
            folder.selectable = false;
    }
    return folder;
}

std::optional<ImapParser::Fetch> ImapParser::parseFetch(const QList<ImapValue> &values)
{
    if (values.size() < 4 || !is(values[0], "*") || !is(values[2], "FETCH")
        || values[3].type != ImapValue::Type::List)
        return std::nullopt;
    Fetch fetch;
    fetch.sequence = values[1].text.toUInt();
    const QList<ImapValue> &items = values[3].items;
    for (qsizetype i = 0; i + 1 < items.size(); i += 2) {
        const ImapValue &value = items[i + 1];
        if (is(items[i], "UID")) {
            fetch.uid = value.text.toUInt();
        } else if (is(items[i], "FLAGS")) {
            for (const ImapValue &flag : value.items)
                fetch.flags << flag.text;
        } else if (items[i].text.left(5).toUpper() == "BODY[") {
            // NIL (atome) : contenu absent.
            fetch.body = value.type == ImapValue::Type::String ? value.text : QByteArray();
        }
    }
    return fetch;
}

QString ImapParser::decodeMailboxName(const QByteArray &raw)
{
    const QString asIs = QString::fromUtf8(raw);
    QString out;
    qsizetype i = 0;
    while (i < raw.size()) {
        const qsizetype amp = raw.indexOf('&', i);
        out += QString::fromUtf8(raw.mid(i, amp < 0 ? -1 : amp - i));
        if (amp < 0)
            break;
        const qsizetype end = raw.indexOf('-', amp);
        if (end < 0)
            return asIs;
        if (end == amp + 1) {
            out += QLatin1Char('&');
        } else {
            QByteArray encoded = raw.mid(amp + 1, end - amp - 1);
            encoded.replace(',', '/');
            const auto result = QByteArray::fromBase64Encoding(encoded, QByteArray::AbortOnBase64DecodingErrors);
            const QByteArray bytes = result ? *result : QByteArray();
            QStringDecoder decoder(QStringDecoder::Utf16BE);
            const QString part = decoder.decode(bytes);
            if (bytes.isEmpty() || bytes.size() % 2 != 0 || decoder.hasError())
                return asIs;
            out += part;
        }
        i = end + 1;
    }
    return out;
}

std::optional<QByteArray> ImapParser::quote(const QByteArray &text)
{
    QByteArray out = "\"";
    for (const char c : text) {
        if (c == '\r' || c == '\n' || c == '\0')
            return std::nullopt;
        if (c == '"' || c == '\\')
            out += '\\';
        out += c;
    }
    return out + '"';
}
