#include "mail/MimeMessage.h"

#include "editor/TextEncoding.h"
#include "mail/HtmlCleaner.h"
#include "ui/BidiControl.h"

#include <QRegularExpression>
#include <QStringDecoder>
#include <QTextBlock>
#include <QTextDocument>

namespace {

constexpr int MaxDepth = 16;
constexpr int MaxParts = 500;
// Au-delà, la conversion ou l'affichage figeraient la fenêtre.
constexpr qsizetype MaxHtml = 1024 * 1024;   // pour tout le message
constexpr qsizetype MaxText = 500 * 1000;
constexpr qsizetype MaxLine = 5000;
constexpr qsizetype MaxHeaders = 1024 * 1024;
constexpr qsizetype MaxHeader = 256 * 1024;   // des milliers de destinataires
constexpr qsizetype MaxParams = 200;
constexpr qsizetype MaxSubject = 1000;
constexpr qsizetype MaxName = 300;
constexpr qsizetype MaxEmail = 320;   // plus que MailAddress::isValid n'en accepte

// Texte court venu de l'expéditeur, sans caractère qui retournerait ce qui le suit.
QString shown(QString text, qsizetype size)
{
    text.truncate(size);
    text.removeIf(isBidiControl);
    return text;
}

// Texte à afficher : longueur bornée, lignes géantes coupées.
QString displayable(const QString &text, bool cut)
{
    QString out;
    for (const QStringView line : QStringView(text).first(qMin(text.size(), MaxText)).split(u'\n')) {
        for (qsizetype pos = 0; pos == 0 || pos < line.size(); pos += MaxLine)
            out += line.sliced(pos, qMin(MaxLine, line.size() - pos)) + u'\n';
    }
    out = out.trimmed();
    if (cut || text.size() > MaxText)
        out += QStringLiteral("\n\n") + QObject::tr("(message trop long : la suite n'est pas affichée)");
    return out;
}

// Document qui ne charge rien : ni image, ni feuille de style, même locales.
class OfflineDocument : public QTextDocument
{
protected:
    QVariant loadResource(int, const QUrl &) override { return QByteArray(); }
};

struct HeaderValue
{
    QByteArray value;                        // en minuscules
    QList<std::pair<QByteArray, QByteArray>> params;

    QByteArray param(const QByteArray &name) const
    {
        for (const auto &[key, text] : params) {
            if (key == name)
                return text;
        }
        return {};
    }
};

// « text/plain; charset="utf-8"; name=… »
HeaderValue parseParams(const QByteArray &header)
{
    QList<QByteArray> parts(1);
    bool quoted = false;
    for (qsizetype i = 0; i < header.size(); ++i) {
        const char c = header[i];
        if (c == '\\' && quoted && i + 1 < header.size())
            parts.last() += header[++i];
        else if (c == '"')
            quoted = !quoted;
        else if (c == ';' && !quoted) {
            if (parts.size() > MaxParams)
                break;
            parts << QByteArray();
        }
        else {
            parts.last() += c;
        }
    }
    HeaderValue result;
    result.value = parts.takeFirst().trimmed().toLower();
    for (const QByteArray &part : std::as_const(parts)) {
        const qsizetype eq = part.indexOf('=');
        if (eq > 0)
            result.params << std::pair{part.first(eq).trimmed().toLower(), part.mid(eq + 1).trimmed()};
    }
    return result;
}

// Paramètre décodé, y compris « nom*=utf-8''… » et ses suites « nom*0*= » (RFC 2231).
QString decodedParam(const HeaderValue &header, const QByteArray &name)
{
    if (const QByteArray plain = header.param(name); !plain.isEmpty())
        return MimeMessage::decodeHeader(plain);
    QByteArray joined = header.param(name + '*');
    bool encoded = !joined.isEmpty();
    for (int i = 0; !encoded || i > 0; ++i) {
        const QByteArray key = name + '*' + QByteArray::number(i);
        QByteArray piece = header.param(key);
        if (piece.isEmpty()) {
            piece = header.param(key + '*');
            encoded = encoded || !piece.isEmpty();
        }
        if (piece.isEmpty() || i > 100)
            break;
        joined += piece;
    }
    if (!encoded)
        return MimeMessage::decodeHeader(joined);
    const qsizetype first = joined.indexOf('\'');
    const qsizetype second = first < 0 ? -1 : joined.indexOf('\'', first + 1);
    if (second < 0)
        return QString::fromUtf8(QByteArray::fromPercentEncoding(joined));
    return MimeMessage::decodeText(QByteArray::fromPercentEncoding(joined.mid(second + 1)), joined.first(first));
}

QByteArray decodeQuotedPrintable(const QByteArray &data, bool header)
{
    QByteArray out;
    out.reserve(data.size());
    for (qsizetype i = 0; i < data.size(); ++i) {
        const char c = data[i];
        if (header && c == '_') {
            out += ' ';
        } else if (c == '=' && i + 2 < data.size() + 1) {
            if (!header && (data.mid(i + 1, 2) == "\r\n" || data.mid(i + 1, 1) == "\n")) {
                i += data[i + 1] == '\r' ? 2 : 1;   // coupure de ligne
                continue;
            }
            bool ok = false;
            const int value = data.mid(i + 1, 2).toInt(&ok, 16);
            if (ok && i + 2 < data.size()) {
                out += static_cast<char>(value);
                i += 2;
            } else {
                out += c;
            }
        } else {
            out += c;
        }
    }
    return out;
}

QByteArray decodeBody(const QByteArray &body, const QByteArray &encoding)
{
    if (encoding == "base64")
        return QByteArray::fromBase64(body);
    if (encoding == "quoted-printable")
        return decodeQuotedPrintable(body, false);
    return body;
}

// En-têtes et corps, séparés par la première ligne vide.
std::pair<QByteArray, QByteArray> split(const QByteArray &raw)
{
    if (raw.startsWith("\r\n"))
        return {{}, raw.mid(2)};
    const qsizetype crlf = raw.indexOf("\r\n\r\n");
    const qsizetype lf = raw.indexOf("\n\n");
    if (crlf >= 0 && (lf < 0 || crlf < lf))
        return {raw.first(crlf), raw.mid(crlf + 4)};
    if (lf >= 0)
        return {raw.first(lf), raw.mid(lf + 2)};
    return {raw, {}};
}

QList<QByteArray> splitParts(const QByteArray &body, const QByteArray &boundary)
{
    const QByteArray marker = "--" + boundary;
    QList<QByteArray> parts;
    qsizetype start = -1;
    qsizetype pos = 0;
    while (parts.size() < MaxParts) {
        pos = body.indexOf(marker, pos);
        if (pos < 0)
            break;
        if (pos > 0 && body[pos - 1] != '\n') {   // au milieu d'une ligne : pas un séparateur
            pos += marker.size();
            continue;
        }
        if (start >= 0) {
            qsizetype end = pos;
            if (end > start && body[end - 1] == '\n')
                --end;
            if (end > start && body[end - 1] == '\r')
                --end;
            parts << body.mid(start, end - start);
        }
        const bool last = body.mid(pos + marker.size(), 2) == "--";
        const qsizetype eol = body.indexOf('\n', pos);
        start = eol < 0 || last ? -1 : eol + 1;
        if (start < 0)
            return parts;
        pos = start;
    }
    if (start >= 0 && parts.size() < MaxParts)   // message tronqué
        parts << body.mid(start);
    return parts;
}

// Prochaine occurrence d'un caractère, pour des positions croissantes : chacune n'est cherchée
// qu'une fois. Fin du texte s'il n'y en a plus.
class NextChar
{
public:
    NextChar(const QByteArray &text, char c) : m_text(text), m_char(c) {}
    qsizetype from(qsizetype pos)
    {
        if (m_found < pos) {
            const qsizetype found = m_text.indexOf(m_char, pos);
            m_found = found < 0 ? m_text.size() : found;
        }
        return m_found;
    }

private:
    const QByteArray &m_text;
    char m_char;
    qsizetype m_found = -1;
};

class Collector
{
public:
    explicit Collector(MimeMessage &message) : m_message(message) {}

    void visit(const QByteArray &raw, int depth)
    {
        if (depth > MaxDepth || ++m_count > MaxParts)
            return;
        const auto [headers, body] = split(raw);
        HeaderValue type = parseParams(MimeMessage::header(headers, "Content-Type"));
        if (type.value.isEmpty())
            type.value = "text/plain";
        const HeaderValue disposition = parseParams(MimeMessage::header(headers, "Content-Disposition"));
        const QByteArray encoding = MimeMessage::header(headers, "Content-Transfer-Encoding").trimmed().toLower();
        const QByteArray boundary = type.param("boundary");
        if (type.value.startsWith("multipart/") && !boundary.isEmpty()) {
            const QList<QByteArray> parts = splitParts(body, boundary);
            if (type.value == "multipart/alternative")
                alternative(parts, depth);
            else
                for (const QByteArray &part : parts)
                    visit(part, depth + 1);
            return;
        }
        QString name = decodedParam(disposition, "filename");
        if (name.isEmpty())
            name = decodedParam(type, "name");
        const bool isText = type.value == "text/plain" || type.value == "text/html";
        if (m_attachmentsOnly) {
            // Autre forme du texte déjà lu : ni elle, ni ses images (Content-ID).
            const bool inlined = disposition.value != "attachment" && !MimeMessage::header(headers, "Content-ID").isEmpty();
            if (name.isEmpty() || inlined)
                return;
        }
        const QByteArray data = decodeBody(body, encoding);
        if (!isText || disposition.value == "attachment" || !name.isEmpty()) {
            if (name.isEmpty())
                name = type.value == "message/rfc822" ? QStringLiteral("message.eml") : QObject::tr("sans nom");
            m_message.attachments << MailAttachment{MimeMessage::safeFileName(name), data};
            return;
        }
        QString text = MimeMessage::decodeText(data, type.param("charset"));
        if (type.value == "text/html") {
            m_cut = m_cut || text.size() > m_html;
            text.truncate(m_html);
            m_html -= text.size();
            text = MimeMessage::htmlToText(text);
        }
        text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
        if (!m_message.text.isEmpty() && !text.trimmed().isEmpty())
            m_message.text += QLatin1String("\n\n");
        m_message.text += text;
    }

    bool isCut() const { return m_cut; }

private:
    // Même contenu sous plusieurs formes : le texte brut s'il dit quelque chose, sinon la suivante.
    // Les formes suivantes peuvent porter les pièces jointes (Apple Mail).
    void alternative(const QList<QByteArray> &parts, int depth)
    {
        const QString before = m_message.text;
        const bool outer = m_attachmentsOnly;
        for (const QByteArray &part : parts) {
            if (!m_attachmentsOnly)
                m_message.text.clear();
            visit(part, depth + 1);
            m_attachmentsOnly = m_attachmentsOnly || !m_message.text.trimmed().isEmpty();
        }
        m_attachmentsOnly = outer;
        if (outer)
            return;   // texte intact
        if (!before.isEmpty())
            m_message.text = before + QLatin1String("\n\n") + m_message.text;
    }

    MimeMessage &m_message;
    int m_count = 0;
    qsizetype m_html = MaxHtml;       // HTML encore convertible
    bool m_cut = false;               // du HTML a été laissé de côté
    bool m_attachmentsOnly = false;   // texte déjà trouvé sous une autre forme
};

} // namespace

QString MailAddress::display() const
{
    return name.isEmpty() || name == email ? email : name + QStringLiteral(" <") + email + QLatin1Char('>');
}

bool MailAddress::isValid(const QString &email)
{
    static const QRegularExpression pattern(QStringLiteral("^[^\\s<>\"(),;:\\\\@\\x00-\\x1f]+@[^\\s<>\"(),;:\\\\@\\x00-\\x1f]+$"));
    return email.size() < 255 && pattern.match(email).hasMatch();
}

QList<MailAddress> MailAddress::parseList(const QByteArray &header)
{
    // Découpé avant de décoder : une virgule dans un nom encodé n'est pas un séparateur.
    QList<MailAddress> result;
    QByteArray name;
    QByteArray email;
    bool quoted = false;
    bool angle = false;
    const auto flush = [&] {
        MailAddress address{MimeMessage::decodeHeader(name.trimmed()), QString::fromUtf8(email.trimmed())};
        if (address.email.isEmpty()) {   // adresse seule, ou « adresse (Nom) »
            static const QRegularExpression commented(QStringLiteral("^(\\S+@\\S+)\\s*\\((.*)\\)$"));
            const QRegularExpressionMatch m = commented.match(address.name);
            address.email = m.hasMatch() ? m.captured(1) : address.name;
            address.name = m.captured(2).trimmed();
        }
        address.name = shown(address.name, MaxName);
        address.email = shown(address.email, MaxEmail);
        if (!address.email.isEmpty())
            result << address;
        name.clear();
        email.clear();
        angle = false;
    };
    NextChar closing(header, ')');
    NextChar opening(header, '<');
    for (qsizetype i = 0; i < header.size(); ++i) {
        const char c = header[i];
        if (quoted && c == '\\' && i + 1 < header.size())
            name += header[++i];
        else if (c == '"' && !angle)
            quoted = !quoted;
        else if (quoted)
            name += c;
        else if (c == '(' && !angle && closing.from(i) < opening.from(i)) {
            // Commentaire : ses virgules ne séparent rien. Parenthèse seule : elle est dans le nom.
            const qsizetype end = closing.from(i);
            name += header.mid(i, end - i + 1);
            i = end;
        } else if (c == '<')
            angle = true;
        else if (c == '>')
            angle = false;
        else if ((c == ',' || c == ';') && !angle)
            flush();
        else if (c == ':' && !angle && email.isEmpty())   // « groupe: adresses; »
            name.clear();
        else
            (angle ? email : name) += c;
    }
    flush();
    return result;
}

QByteArray MimeMessage::header(const QByteArray &headers, const char *name)
{
    const QByteArray wanted = QByteArray(name) + ':';
    QByteArray value;
    bool found = false;
    const QByteArrayView all = QByteArrayView(headers).first(qMin(headers.size(), MaxHeaders));
    for (qsizetype pos = 0; pos < all.size() && value.size() < MaxHeader;) {
        const qsizetype eol = all.indexOf('\n', pos);
        QByteArrayView line = all.sliced(pos, (eol < 0 ? all.size() : eol) - pos);
        pos += line.size() + 1;
        if (line.endsWith('\r'))
            line.chop(1);
        const bool folded = !line.isEmpty() && (line[0] == ' ' || line[0] == '\t');
        if (found) {
            if (!folded)
                break;
            value.append(' ').append(line.trimmed());
        } else if (!folded && line.first(qMin(line.size(), wanted.size())).compare(wanted, Qt::CaseInsensitive) == 0) {
            found = true;
            value = line.sliced(wanted.size()).trimmed().toByteArray();
        }
    }
    value.truncate(MaxHeader);
    return value;
}

QString MimeMessage::decodeText(const QByteArray &data, const QByteArray &charset)
{
    const QByteArray name = charset.trimmed().toLower();
    if (!name.isEmpty() && name != "us-ascii" && name != "utf-8") {
        QStringDecoder decoder(name.constData());
        if (decoder.isValid())
            return decoder.decode(data);
    }
    // UTF-8, ou charset absent ou menteur : UTF-8 s'il est valide, sinon Latin-1 ou Windows-1252.
    const TextEncoding::Decoded decoded = TextEncoding::decode(data);
    return decoded.text;
}

QString MimeMessage::decodeHeader(const QByteArray &value)
{
    static const QRegularExpression word(QStringLiteral("=\\?([^?\\s]+)\\?([bBqQ])\\?([^?]*)\\?="));
    if (!value.contains("=?"))
        return decodeText(value, {}).simplified();
    const QString text = QString::fromLatin1(value);
    QString out;
    qsizetype last = 0;
    QByteArray pending;          // un caractère peut être coupé entre deux mots encodés
    QByteArray pendingCharset;
    const auto flush = [&] {
        out += decodeText(pending, pendingCharset);
        pending.clear();
    };
    for (auto it = word.globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString between = text.mid(last, m.capturedStart() - last);
        const QByteArray charset = m.captured(1).section(QLatin1Char('*'), 0, 0).toLatin1().toLower();
        // Le blanc entre deux mots encodés ne compte pas.
        const bool adjacent = last > 0 && between.trimmed().isEmpty();
        if (!adjacent || charset != pendingCharset)
            flush();
        if (!adjacent)
            out += decodeText(between.toLatin1(), {});
        pendingCharset = charset;
        const QByteArray encoded = m.captured(3).toLatin1();
        pending += m.captured(2).compare(QLatin1String("b"), Qt::CaseInsensitive) == 0 ? QByteArray::fromBase64(encoded)
                                                                                   : decodeQuotedPrintable(encoded, true);
        last = m.capturedEnd();
    }
    flush();
    out += decodeText(text.mid(last).toLatin1(), {});
    return out.simplified();
}

QString MimeMessage::decodeSubject(const QByteArray &headers)
{
    return shown(decodeHeader(header(headers, "Subject")), MaxSubject);
}

QString MimeMessage::htmlToText(const QString &html)
{
    OfflineDocument document;
    document.setUndoRedoEnabled(false);
    document.setHtml(HtmlCleaner::clean(html.left(MaxHtml)));
    QString out;
    int blank = 0;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        QString line;
        QString link;        // adresse du lien en cours, et son texte
        QString linkText;
        const auto closeLink = [&] {
            const QString shown = linkText.trimmed();
            if (!link.isEmpty() && !shown.isEmpty() && shown != link && QStringLiteral("mailto:") + shown != link)
                line += QStringLiteral(" <") + link + QLatin1Char('>');
            link.clear();
            linkText.clear();
        };
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            const QTextCharFormat format = fragment.charFormat();
            const QString href = format.isAnchor() ? format.anchorHref() : QString();
            if (href != link) {
                closeLink();
                link = href;
            }
            QString text = fragment.text();
            text.remove(QChar::ObjectReplacementCharacter);   // image
            line += text;
            linkText += text;
        }
        closeLink();
        line.replace(QChar::LineSeparator, QLatin1Char('\n')).replace(QChar::Nbsp, QLatin1Char(' '));
        while (!line.isEmpty() && line.back().isSpace())
            line.chop(1);
        // Une mise en page en tableaux laisse des dizaines de lignes vides.
        blank = line.isEmpty() ? blank + 1 : 0;
        if (blank <= 1)
            out += line + QLatin1Char('\n');
    }
    return out.trimmed();
}

QString MimeMessage::safeFileName(const QString &name)
{
    QString safe;
    for (const QChar c : name) {
        const bool bad = c == QLatin1Char('/') || c == QLatin1Char('\\') || c.category() == QChar::Other_Control
            || c.category() == QChar::Other_Format;   // inverse le sens : « exe.pdf » pour « fdp.exe »
        safe += bad ? QLatin1Char('_') : c;
    }
    safe = safe.trimmed();
    while (safe.startsWith(QLatin1Char('.')))   // ni « .. » ni fichier caché
        safe.remove(0, 1);
    return safe.isEmpty() ? QStringLiteral("piece-jointe") : safe.left(120);
}

QDateTime MimeMessage::parseDate(const QByteArray &value)
{
    static const QRegularExpression comment(QStringLiteral("\\([^()]*\\)"));
    return QDateTime::fromString(QString::fromLatin1(value).remove(comment).simplified(), Qt::RFC2822Date);
}

MimeMessage MimeMessage::parse(const QByteArray &raw)
{
    MimeMessage message;
    const QByteArray headers = split(raw).first;
    message.subject = decodeSubject(headers);
    message.from = MailAddress::parseList(header(headers, "From"));
    message.to = MailAddress::parseList(header(headers, "To"));
    message.cc = MailAddress::parseList(header(headers, "Cc"));
    message.replyTo = MailAddress::parseList(header(headers, "Reply-To"));
    message.date = parseDate(header(headers, "Date"));
    message.messageId = header(headers, "Message-ID");
    message.references = header(headers, "References");
    Collector collector(message);
    collector.visit(raw, 0);
    message.text = displayable(message.text, collector.isCut());
    return message;
}
