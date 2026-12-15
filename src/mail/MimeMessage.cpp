#include "mail/MimeMessage.h"

#include <QHash>
#include <QMap>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QTextDocumentFragment>

#include <algorithm>

namespace {

using Headers = QHash<QByteArray, QByteArray>;   // noms en minuscules, premier gardé

struct Part
{
    Headers headers;
    QByteArray body;
};

// « type/sous-type; nom=valeur; … »
struct Field
{
    QByteArray value;   // en minuscules
    QHash<QByteArray, QString> params;
    QByteArray param(const char *name) const { return params.value(name).toUtf8(); }
};

struct Context
{
    QStringList attachments;
    int parts = 0;
};

struct Body
{
    QString text;
    bool fromHtml = false;
};

Part splitPart(const QByteArray &raw)
{
    Part part;
    QByteArray name, value;
    const auto store = [&] {
        if (!name.isEmpty() && !part.headers.contains(name))
            part.headers.insert(name, value.trimmed());
        name.clear();
    };
    qsizetype pos = 0;
    while (pos < raw.size()) {
        qsizetype end = raw.indexOf('\n', pos);
        if (end < 0)
            end = raw.size();
        QByteArray line = raw.mid(pos, end - pos);
        if (line.endsWith('\r'))
            line.chop(1);
        pos = end + 1;
        if (line.isEmpty())
            break;   // fin des en-têtes
        if (line[0] == ' ' || line[0] == '\t') {
            value += line;   // ligne repliée
            continue;
        }
        store();
        const qsizetype colon = line.indexOf(':');
        if (colon > 0) {
            name = line.left(colon).trimmed().toLower();
            value = line.mid(colon + 1);
        }
    }
    store();
    part.body = raw.mid(pos);
    return part;
}

QByteArray decodeQuotedPrintable(const QByteArray &in, bool header)
{
    QByteArray out;
    out.reserve(in.size());
    for (qsizetype i = 0; i < in.size(); ++i) {
        const char c = in[i];
        if (header && c == '_') {
            out += ' ';
        } else if (c != '=') {
            out += c;
        } else if (!header && i + 1 < in.size() && in[i + 1] == '\n') {
            ++i;   // coupure de ligne
        } else if (!header && i + 2 < in.size() && in[i + 1] == '\r' && in[i + 2] == '\n') {
            i += 2;
        } else {
            bool ok = false;
            const int code = i + 2 < in.size() ? in.mid(i + 1, 2).toInt(&ok, 16) : 0;
            if (ok) {
                out += static_cast<char>(code);
                i += 2;
            } else {
                out += c;
            }
        }
    }
    return out;
}

// « UTF-8''nom%20encod%C3%A9 » (RFC 2231).
QString decodeExtended(const QByteArray &value)
{
    const qsizetype first = value.indexOf('\'');
    const qsizetype second = first < 0 ? -1 : value.indexOf('\'', first + 1);
    if (second < 0)
        return MimeMessage::decodeText(QByteArray::fromPercentEncoding(value), {});
    return MimeMessage::decodeText(QByteArray::fromPercentEncoding(value.mid(second + 1)), value.left(first));
}

Field parseField(const QByteArray &header)
{
    // Découpage sur « ; », hors guillemets.
    QByteArrayList pieces{{}};
    bool quoted = false;
    for (qsizetype i = 0; i < header.size(); ++i) {
        const char c = header[i];
        if (quoted && c == '\\' && i + 1 < header.size())
            pieces.last() += header[++i];
        else if (c == '"')
            quoted = !quoted;
        else if (c == ';' && !quoted)
            pieces.append(QByteArray());
        else
            pieces.last() += c;
    }
    Field field;
    field.value = pieces.takeFirst().trimmed().toLower();
    QHash<QByteArray, QMap<int, QByteArray>> split;   // « nom*0 », « nom*1* »…
    for (const QByteArray &piece : std::as_const(pieces)) {
        const qsizetype equal = piece.indexOf('=');
        if (equal <= 0)
            continue;
        QByteArray name = piece.left(equal).trimmed().toLower();
        const QByteArray value = piece.mid(equal + 1).trimmed();
        const qsizetype star = name.indexOf('*');
        if (star < 0) {
            if (!field.params.contains(name))
                field.params.insert(name, MimeMessage::decodeHeader(value));
        } else if (star == name.size() - 1) {
            field.params.insert(name.left(star), decodeExtended(value));
        } else {
            QByteArray index = name.mid(star + 1);
            if (index.endsWith('*'))
                index.chop(1);
            split[name.left(star)].insert(index.toInt(), value);
        }
    }
    for (auto it = split.cbegin(); it != split.cend(); ++it)
        field.params.insert(it.key(), decodeExtended(it.value().values().join()));
    return field;
}

QByteArray decodeBody(const Part &part)
{
    const QByteArray encoding = part.headers.value("content-transfer-encoding").toLower();
    if (encoding == "base64")
        return QByteArray::fromBase64(part.body);
    if (encoding == "quoted-printable")
        return decodeQuotedPrintable(part.body, false);
    return part.body;
}

// Parties d'un corps multipart ; la dernière peut être incomplète (message coupé).
QByteArrayList splitMultipart(const QByteArray &body, const QByteArray &boundary, int max)
{
    QByteArrayList parts;
    const QByteArray mark = "--" + boundary;
    qsizetype start = -1;   // début de la partie en cours ; -1 : préambule
    qsizetype pos = 0;
    while (pos < body.size() && parts.size() < max) {
        qsizetype end = body.indexOf('\n', pos);
        if (end < 0)
            end = body.size();
        if (QByteArrayView(body).sliced(pos).startsWith(mark)) {
            const QByteArray rest = body.mid(pos + mark.size(), end - pos - mark.size()).trimmed();
            if (rest.isEmpty() || rest == "--") {
                if (start >= 0)
                    parts << body.mid(start, pos - start);
                start = end + 1;
                if (!rest.isEmpty())
                    return parts;
            }
        }
        pos = end + 1;
    }
    if (start >= 0 && start < body.size() && parts.size() < max)
        parts << body.mid(start);
    return parts;
}

QString htmlToText(const QString &html)
{
    QString text = QTextDocumentFragment::fromHtml(html).toPlainText();
    text.remove(QChar::ObjectReplacementCharacter);   // images
    static const QRegularExpression blank(QStringLiteral("\\n[ \\t]*(?:\\n[ \\t]*){2,}"));
    return text.replace(blank, QStringLiteral("\n\n"));
}

// skipHtml : une version en texte brut a déjà été trouvée.
Body render(const QByteArray &raw, int depth, bool skipHtml, Context &context)
{
    if (depth > MimeMessage::MaxDepth || ++context.parts > MimeMessage::MaxParts)
        return {};
    const Part part = splitPart(raw);
    Field type = parseField(part.headers.value("content-type"));
    if (type.value.isEmpty())
        type.value = "text/plain";
    const Field disposition = parseField(part.headers.value("content-disposition"));

    if (type.value.startsWith("multipart/") && !type.param("boundary").isEmpty()) {
        const bool alternative = type.value == "multipart/alternative";
        Body result;
        const QByteArrayList children = splitMultipart(part.body, type.param("boundary"), MimeMessage::MaxParts);
        for (const QByteArray &child : children) {
            const bool havePlain = alternative && !result.text.isEmpty() && !result.fromHtml;
            const Body body = render(child, depth + 1, skipHtml || havePlain, context);
            if (body.text.trimmed().isEmpty())
                continue;
            if (result.text.isEmpty()) {
                result = body;
            } else if (alternative) {
                if (result.fromHtml && !body.fromHtml)
                    result = body;
            } else {
                result.text += QLatin1Char('\n') + body.text;
                result.fromHtml = result.fromHtml || body.fromHtml;
            }
        }
        return result;
    }

    const bool plain = type.value == "text/plain";
    const bool html = type.value == "text/html";
    if (disposition.value == "attachment" || (!plain && !html)) {
        QString name = disposition.params.value("filename");
        if (name.isEmpty())
            name = type.params.value("name");
        if (name.isEmpty())
            name = QLatin1Char('(') + MimeMessage::decodeHeader(type.value) + QLatin1Char(')');
        context.attachments << name;
        return {};
    }
    if (html && skipHtml)
        return {};
    QByteArray bytes = decodeBody(part);
    if (html)
        bytes.truncate(MimeMessage::MaxHtml);
    Body body;
    body.text = MimeMessage::decodeText(bytes, type.param("charset"));
    body.text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    if (html) {
        body.text = htmlToText(body.text);
        body.fromHtml = true;
    }
    return body;
}

} // namespace

QString MimeMessage::decodeText(const QByteArray &bytes, const QByteArray &charset)
{
    const QByteArray name = charset.trimmed().toLower();
    // us-ascii est souvent annoncé à tort : même repli que sans jeu de caractères.
    if (!name.isEmpty() && name != "us-ascii") {
        // Latin-1 annoncé = windows-1252 en pratique (guillemets, €).
        for (const QByteArray &candidate : {name == "iso-8859-1" ? QByteArray("windows-1252") : name, name}) {
            QStringDecoder decoder(candidate.constData(), QStringDecoder::Flag::Stateless);
            if (decoder.isValid())
                return decoder.decode(bytes);
        }
    }
    // Sans état : une suite incomplète en fin de texte est une erreur, pas une attente.
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString text = utf8.decode(bytes);
    return utf8.hasError() ? QString::fromLatin1(bytes) : text;
}

QString MimeMessage::decodeHeader(const QByteArray &value)
{
    static const QRegularExpression word(
        QStringLiteral("=\\?([^?\\s*]+)(?:\\*[^?\\s]*)?\\?([bBqQ])\\?([^?]*)\\?="));
    const QString latin = QString::fromLatin1(value);   // un caractère par octet
    QString out;
    // Mots encodés qui se suivent dans le même jeu : octets réunis avant décodage (un
    // caractère peut être coupé entre deux mots), espace entre eux ignoré.
    QByteArray pending, pendingCharset;
    const auto flush = [&] {
        out += decodeText(pending, pendingCharset);
        pending.clear();
        pendingCharset.clear();
    };
    qsizetype last = 0;
    bool afterWord = false;
    auto matches = word.globalMatch(latin);
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        const QByteArray between = value.mid(last, match.capturedStart() - last);
        const QByteArray charset = match.captured(1).toLatin1().toLower();
        if (!afterWord || !between.trimmed().isEmpty()) {
            flush();
            out += decodeText(between, {});
        } else if (charset != pendingCharset) {
            flush();
        }
        const QByteArray data = match.captured(3).toLatin1();
        pendingCharset = charset;
        pending += match.captured(2).toLower() == QLatin1String("b") ? QByteArray::fromBase64(data)
                                                                    : decodeQuotedPrintable(data, true);
        last = match.capturedEnd();
        afterWord = true;
    }
    flush();
    out += decodeText(value.mid(last), {});

    for (QChar &c : out) {
        if (c.category() == QChar::Other_Control)
            c = QLatin1Char(' ');
    }
    static const QRegularExpression direction(QStringLiteral("[\\x{200E}\\x{200F}\\x{202A}-\\x{202E}\\x{2066}-\\x{2069}]"));
    out.remove(direction);
    return out.simplified();
}

QDateTime MimeMessage::parseDate(const QByteArray &value)
{
    QString text = QString::fromLatin1(value);
    static const QRegularExpression comment(QStringLiteral("\\([^)]*\\)"));
    static const QRegularExpression zone(QStringLiteral("\\b(?:GMT|UTC?|Z)$"));
    text = text.remove(comment).simplified();
    text.replace(zone, QStringLiteral("+0000"));
    return QDateTime::fromString(text, Qt::RFC2822Date);
}

MimeMessage MimeMessage::parse(const QByteArray &raw)
{
    MimeMessage message;
    const Headers headers = splitPart(raw).headers;
    message.from = decodeHeader(headers.value("from"));
    message.to = decodeHeader(headers.value("to"));
    message.subject = decodeHeader(headers.value("subject"));
    message.date = parseDate(headers.value("date"));
    Context context;
    const Body body = render(raw, 0, false, context);
    message.text = body.text;
    message.fromHtml = body.fromHtml;
    message.attachments = context.attachments;
    return message;
}
