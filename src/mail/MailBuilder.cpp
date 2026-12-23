#include "mail/MailBuilder.h"

#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QMimeDatabase>
#include <QUrl>
#include <QUuid>

#include <algorithm>

namespace {

constexpr qint64 MaxAttachments = 25 * 1000 * 1000;   // au-delà, presque tous les serveurs refusent

QByteArray base64Lines(const QByteArray &data)
{
    const QByteArray encoded = data.toBase64();
    QByteArray lines;
    lines.reserve(encoded.size() + encoded.size() / 38 + 2);
    for (qsizetype i = 0; i < encoded.size(); i += 76)
        lines += encoded.mid(i, 76) + "\r\n";
    return lines;
}

// Identifiant de message reçu, recopié dans une réponse : ASCII visible seulement.
QByteArray cleanIds(const QByteArray &ids)
{
    QByteArray clean;
    for (const char c : ids)
        clean += c > 0x20 && c < 0x7f ? c : ' ';
    return clean.simplified();
}

QByteArray addressList(const QList<MailAddress> &addresses)
{
    QByteArrayList parts;
    for (const MailAddress &address : addresses) {
        const QByteArray email = address.email.toUtf8();
        if (address.name.isEmpty()) {
            parts << email;
            continue;
        }
        QByteArray name = MailBuilder::encodeHeader(address.name);
        if (!name.startsWith("=?"))
            name = '"' + name.replace('\\', "\\\\").replace('"', "\\\"") + '"';
        parts << name + " <" + email + '>';
    }
    return parts.join(",\r\n ");
}

} // namespace

QByteArray MailBuilder::encodeHeader(const QString &text)
{
    const QString line = text.simplified();   // plus aucun retour à la ligne
    const bool ascii = std::all_of(line.begin(), line.end(), [](QChar c) { return c.unicode() >= 0x20 && c.unicode() < 0x7f; });
    if (ascii && line.size() < 70 && !line.contains(QLatin1String("=?")))
        return line.toLatin1();
    // Mots de 75 caractères au plus, sans couper un caractère en deux.
    QByteArrayList words;
    QByteArray piece;
    for (const char32_t c : line.toUcs4()) {
        const QByteArray next = QString::fromUcs4(&c, 1).toUtf8();
        if (piece.size() + next.size() > 42) {
            words << "=?utf-8?B?" + piece.toBase64() + "?=";
            piece.clear();
        }
        piece += next;
    }
    if (!piece.isEmpty())
        words << "=?utf-8?B?" + piece.toBase64() + "?=";
    return words.join("\r\n ");
}

MailBuilder::Result MailBuilder::build(const MailDraft &draft, const MailAddress &from, const QDateTime &date)
{
    Result result;
    const auto fail = [&result](const QString &error) {
        result.error = error;
        return result;
    };
    if (!MailAddress::isValid(from.email))
        return fail(QObject::tr("ton adresse (mail.address dans config.json) n'est pas valide"));
    const auto addresses = [&result](const QString &field) {
        const QList<MailAddress> list = MailAddress::parseList(field.toUtf8());
        for (const MailAddress &address : list) {
            if (!MailAddress::isValid(address.email))
                result.error = QObject::tr("adresse non valide : %1").arg(address.email);
            else if (!result.recipients.contains(address.email, Qt::CaseInsensitive))
                result.recipients << address.email;
        }
        return list;
    };
    const QList<MailAddress> to = addresses(draft.to);
    const QList<MailAddress> cc = addresses(draft.cc);
    addresses(draft.bcc);   // dans l'enveloppe seulement, jamais dans le message
    if (!result.error.isEmpty())
        return result;
    if (result.recipients.isEmpty())
        return fail(QObject::tr("aucun destinataire"));

    const QByteArray domain = from.email.section(QLatin1Char('@'), 1).toUtf8();
    QByteArray &out = result.data;
    out += "From: " + addressList({from}) + "\r\n";
    if (!to.isEmpty())
        out += "To: " + addressList(to) + "\r\n";
    if (!cc.isEmpty())
        out += "Cc: " + addressList(cc) + "\r\n";
    out += "Subject: " + encodeHeader(draft.subject) + "\r\n";
    out += "Date: " + date.toString(Qt::RFC2822Date).toLatin1() + "\r\n";
    out += "Message-ID: <" + QUuid::createUuid().toByteArray(QUuid::WithoutBraces) + '@' + domain + ">\r\n";
    if (const QByteArray id = cleanIds(draft.inReplyTo); !id.isEmpty()) {
        out += "In-Reply-To: " + id + "\r\n";
        out += "References: " + cleanIds(draft.references + ' ' + id).split(' ').join("\r\n ") + "\r\n";
    }
    out += "MIME-Version: 1.0\r\n";

    QString body = draft.text;
    body.replace(QLatin1String("\r\n"), QLatin1String("\n")).replace(QLatin1Char('\n'), QLatin1String("\r\n"));
    const QByteArray textPart = "Content-Type: text/plain; charset=utf-8\r\nContent-Transfer-Encoding: base64\r\n\r\n"
                                + base64Lines(body.toUtf8());
    if (draft.attachments.isEmpty()) {
        out += textPart;
        return result;
    }
    const QByteArray boundary = "ik-" + QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
    out += "Content-Type: multipart/mixed; boundary=\"" + boundary + "\"\r\n\r\n--" + boundary + "\r\n" + textPart;
    qint64 total = 0;
    for (const QString &path : draft.attachments) {
        QFile file(path);
        const QString name = QFileInfo(path).fileName();
        if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly))
            return fail(QObject::tr("pièce jointe illisible : %1").arg(name));
        total += file.size();
        if (total > MaxAttachments)
            return fail(QObject::tr("pièces jointes trop lourdes (25 Mo au plus)"));
        out += "--" + boundary + "\r\nContent-Type: " + QMimeDatabase().mimeTypeForFile(path).name().toLatin1()
               + "\r\nContent-Transfer-Encoding: base64\r\nContent-Disposition: attachment;\r\n filename*=utf-8''"
               + QUrl::toPercentEncoding(name) + "\r\n\r\n" + base64Lines(file.readAll());
    }
    out += "--" + boundary + "--\r\n";
    return result;
}

MailDraft MailBuilder::reply(const MimeMessage &message, bool all, const QString &ownAddress)
{
    MailDraft draft;
    const auto own = [&ownAddress](const MailAddress &a) { return a.email.compare(ownAddress, Qt::CaseInsensitive) == 0; };
    // Nom entre guillemets : une virgule y couperait l'adresse en deux.
    const auto text = [](const MailAddress &a) {
        QString name = a.name;
        name.remove(QLatin1Char('"')).remove(QLatin1Char('\\'));
        return name.isEmpty() ? a.email : QLatin1Char('"') + name + QStringLiteral("\" <") + a.email + QLatin1Char('>');
    };
    QList<MailAddress> to = message.replyTo.isEmpty() ? message.from : message.replyTo;
    if (!to.isEmpty() && std::all_of(to.cbegin(), to.cend(), own))
        to = message.to;   // réponse à un de ses propres messages
    QStringList seen;
    const auto collect = [&](const QList<MailAddress> &list) {
        QStringList parts;
        for (const MailAddress &address : list) {
            if (seen.contains(address.email.toLower()))
                continue;
            seen << address.email.toLower();
            parts << text(address);
        }
        return parts;
    };
    draft.to = collect(to).join(QStringLiteral(", "));
    if (all) {
        seen << ownAddress.toLower();
        draft.cc = collect(message.to + message.cc).join(QStringLiteral(", "));
    }
    draft.subject = message.subject.startsWith(QLatin1String("Re:"), Qt::CaseInsensitive)
        ? message.subject : QStringLiteral("Re: ") + message.subject;
    draft.inReplyTo = message.messageId;
    draft.references = message.references;
    const QString who = message.from.isEmpty() ? QString() : message.from.first().display();
    draft.text = QObject::tr("\n\nLe %1, %2 a écrit :\n")
                     .arg(QLocale(QLocale::French).toString(message.date.toLocalTime(), QStringLiteral("d MMMM yyyy 'à' HH:mm")), who);
    for (const QString &line : message.text.split(QLatin1Char('\n')))
        draft.text += (line.startsWith(QLatin1Char('>')) ? QStringLiteral(">") : QStringLiteral("> ")) + line + QLatin1Char('\n');
    return draft;
}
