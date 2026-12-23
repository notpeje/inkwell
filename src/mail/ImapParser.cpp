#include "mail/ImapParser.h"

#include <algorithm>

namespace {

constexpr qsizetype MaxResponse = 64 * 1024 * 1024;
constexpr qsizetype MaxLine = 1024 * 1024;   // hors littéraux
constexpr int MaxDepth = 50;
constexpr int MaxItems = 100000;

// Littéral annoncé en fin de ligne (« … {123} ») ; -1 : aucun.
qint64 literalAt(QByteArrayView line)
{
    if (!line.endsWith('}'))
        return -1;
    const qsizetype open = line.lastIndexOf('{');
    if (open < 0)
        return -1;
    QByteArrayView digits = line.sliced(open + 1, line.size() - open - 2);
    if (digits.endsWith('+'))
        digits.chop(1);
    bool ok = false;
    const qint64 size = digits.toLongLong(&ok);
    return ok && size >= 0 ? size : -1;
}

class Reader
{
public:
    explicit Reader(const QByteArray &data) : m_data(data) {}

    QList<ImapValue> list(int depth, bool nested)
    {
        QList<ImapValue> items;
        while (m_pos < m_data.size()) {
            const char c = m_data[m_pos];
            if (m_items > MaxItems) {   // réponse piégée : abandon
                m_pos = m_data.size();
                return items;
            }
            if (c == ' ' || c == '\r' || c == '\n') {
                ++m_pos;
            } else if (c == ')') {
                ++m_pos;
                if (nested)
                    return items;
            } else if (c == '(') {
                ++m_pos;
                ++m_items;
                if (depth >= MaxDepth) {   // réponse piégée : abandon
                    m_pos = m_data.size();
                    return items;
                }
                ImapValue value;
                value.type = ImapValue::Type::List;
                value.items = list(depth + 1, true);
                items << value;
            } else {
                ++m_items;
                items << scalar();
            }
        }
        return items;
    }

private:
    ImapValue scalar()
    {
        ImapValue value;
        if (m_data[m_pos] == '"') {
            value.type = ImapValue::Type::String;
            for (++m_pos; m_pos < m_data.size() && m_data[m_pos] != '"'; ++m_pos) {
                if (m_data[m_pos] == '\\' && m_pos + 1 < m_data.size())
                    ++m_pos;
                value.text += m_data[m_pos];
            }
            ++m_pos;
            return value;
        }
        if (m_data[m_pos] == '{') {
            // Longueur seule entre accolades : inutile de chercher la fin de ligne plus loin.
            const QByteArrayView start = QByteArrayView(m_data).sliced(m_pos, qMin<qsizetype>(32, m_data.size() - m_pos));
            const qsizetype length = start.indexOf("\r\n");
            const qsizetype eol = m_pos + length;
            const qint64 size = length < 0 ? -1 : literalAt(start.first(length));
            if (size >= 0 && eol + 2 + size <= m_data.size()) {
                value.type = ImapValue::Type::String;
                value.text = m_data.mid(eol + 2, size);
                m_pos = eol + 2 + size;
                return value;
            }
        }
        // Atome ; ce qui est entre crochets en fait partie (« BODY[HEADER.FIELDS (FROM)] »).
        const qsizetype start = m_pos;
        int brackets = 0;
        for (; m_pos < m_data.size(); ++m_pos) {
            const char c = m_data[m_pos];
            if (c == '\r' || c == '\n')
                break;
            if (c == '[')
                ++brackets;
            else if (c == ']' && brackets > 0)
                --brackets;
            else if (brackets == 0 && m_pos > start && (c == ' ' || c == '(' || c == ')'))
                break;
        }
        value.text = m_data.mid(start, m_pos - start);
        value.type = value.text.compare("NIL", Qt::CaseInsensitive) == 0 ? ImapValue::Type::Nil : ImapValue::Type::Atom;
        return value;
    }

    const QByteArray &m_data;
    qsizetype m_pos = 0;
    int m_items = 0;
};

} // namespace

bool ImapValue::isAtom(const char *name) const
{
    return type == Type::Atom && text.compare(name, Qt::CaseInsensitive) == 0;
}

ImapValue ImapValue::after(const char *name) const
{
    for (qsizetype i = 0; i + 1 < items.size(); i += 2) {
        if (items.at(i).isAtom(name))
            return items.at(i + 1);
    }
    return {};
}

qsizetype ImapParser::responseSize(const QByteArray &buffer, qsizetype *needed, qsizetype *from)
{
    qsizetype pos = from ? *from : 0;
    while (true) {
        if (from)
            *from = pos;
        const qsizetype eol = buffer.indexOf("\r\n", pos);
        if (eol < 0) {
            if (needed)
                *needed = buffer.size() + 1;
            return buffer.size() - pos > MaxLine ? -1 : 0;
        }
        const qint64 literal = literalAt(QByteArrayView(buffer).sliced(pos, eol - pos));
        if (literal < 0)
            return eol + 2;
        if (literal > MaxResponse || eol + literal > MaxResponse)
            return -1;
        pos = eol + 2 + literal;
        if (pos > buffer.size()) {
            if (needed)
                *needed = pos + 2;
            return 0;
        }
    }
}

QList<ImapValue> ImapParser::parse(const QByteArray &response)
{
    return Reader(response).list(0, false);
}

QByteArray ImapParser::quoted(const QByteArray &text)
{
    if (std::any_of(text.begin(), text.end(), [](char c) { return c < 0x20 || c == 0x7f; }))
        return {};   // char signé : les octets au-delà de 127 sont négatifs, donc refusés aussi
    QByteArray escaped = text;
    escaped.replace('\\', "\\\\").replace('"', "\\\"");
    return '"' + escaped + '"';
}

QString ImapParser::decodeFolder(const QByteArray &name)
{
    QString out;
    for (qsizetype i = 0; i < name.size(); ++i) {
        if (name[i] != '&') {
            out += QLatin1Char(name[i]);
            continue;
        }
        const qsizetype end = name.indexOf('-', i);
        if (end < 0)
            return QString::fromUtf8(name);
        if (end == i + 1) {
            out += QLatin1Char('&');
        } else {
            QByteArray base = name.mid(i + 1, end - i - 1);
            const QByteArray bytes = QByteArray::fromBase64(base.replace(',', '/'));
            for (qsizetype b = 0; b + 1 < bytes.size(); b += 2)
                out += QChar(static_cast<char16_t>((static_cast<uchar>(bytes[b]) << 8) | static_cast<uchar>(bytes[b + 1])));
        }
        i = end;
    }
    return out;
}
