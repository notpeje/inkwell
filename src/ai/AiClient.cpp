#include "ai/AiClient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

AiClient::AiClient(QObject *parent)
    : QObject(parent)
{
}

AiClient::~AiClient()
{
    cancel();
}

QUrl AiClient::endpoint(const QString &base, const QString &path)
{
    QString b = base.trimmed();
    while (b.endsWith(QLatin1Char('/')))
        b.chop(1);
    QString p = path;
    while (p.startsWith(QLatin1Char('/')))
        p.remove(0, 1);
    const QUrl url(b + QLatin1Char('/') + p, QUrl::StrictMode);
    const QString scheme = url.scheme();
    if (!url.isValid() || url.host().isEmpty() || (scheme != QLatin1String("http") && scheme != QLatin1String("https")))
        return {};
    return url;
}

QString AiClient::contentOf(const QByteArray &body)
{
    const QJsonObject root = QJsonDocument::fromJson(body).object();
    const QJsonArray choices = root.value(QLatin1String("choices")).toArray();
    if (choices.isEmpty())
        return {};
    return choices.first().toObject().value(QLatin1String("message")).toObject()
        .value(QLatin1String("content")).toString();
}

QStringList AiClient::modelsOf(const QByteArray &body)
{
    QStringList ids;
    const QJsonArray data = QJsonDocument::fromJson(body).object().value(QLatin1String("data")).toArray();
    for (const QJsonValue &m : data) {
        const QString id = m.toObject().value(QLatin1String("id")).toString();
        if (!id.isEmpty())
            ids << id;
    }
    return ids;
}

QString AiClient::errorOf(const QByteArray &body)
{
    const QJsonValue error = QJsonDocument::fromJson(body).object().value(QLatin1String("error"));
    if (error.isString())
        return error.toString();
    return error.toObject().value(QLatin1String("message")).toString();
}

bool AiClient::chat(const AiSettings &settings, const QJsonArray &messages)
{
    QJsonObject request;
    request.insert(QLatin1String("model"), settings.model);
    request.insert(QLatin1String("messages"), messages);
    request.insert(QLatin1String("temperature"), 0.2);
    request.insert(QLatin1String("stream"), false);
    const QByteArray body = QJsonDocument(request).toJson(QJsonDocument::Compact);
    return start(settings, Kind::Chat, &body);
}

bool AiClient::listModels(const AiSettings &settings)
{
    return start(settings, Kind::Models, nullptr);
}

bool AiClient::start(const AiSettings &settings, Kind kind, const QByteArray *body)
{
    if (isBusy())
        return false;
    if (!settings.isConfigured()) {
        Q_EMIT failed(tr("IA non configurée : section « ai » de config.json (url, model)"));
        return false;
    }
    QNetworkReply *reply = send(settings, kind == Kind::Chat ? QStringLiteral("chat/completions")
                                                             : QStringLiteral("models"), body);
    if (!reply) {
        Q_EMIT failed(tr("ai.url invalide : adresse http:// ou https:// attendue"));
        return false;
    }
    m_kind = kind;
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, &AiClient::onFinished);
    Q_EMIT busyChanged(true);
    return true;
}

QNetworkReply *AiClient::send(const AiSettings &settings, const QString &path, const QByteArray *body)
{
    const QUrl url = endpoint(settings.url, path);
    if (!url.isValid())
        return nullptr;
    if (!m_network)
        m_network = std::make_unique<QNetworkAccessManager>();
    QNetworkRequest request(url);
    request.setTransferTimeout(m_timeoutMs);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    // Pas de redirection : la clé ne doit pas partir vers un autre serveur.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    if (!settings.apiKey.isEmpty())
        request.setRawHeader("Authorization", "Bearer " + settings.apiKey.toUtf8());
    return body ? m_network->post(request, *body) : m_network->get(request);
}

void AiClient::cancel()
{
    if (!m_reply)
        return;
    QNetworkReply *reply = m_reply;
    m_reply = nullptr;
    disconnect(reply, nullptr, this, nullptr);
    reply->abort();
    reply->deleteLater();
    Q_EMIT busyChanged(false);
}

void AiClient::onFinished()
{
    QNetworkReply *reply = m_reply;
    if (!reply || reply != sender())
        return;
    m_reply = nullptr;
    reply->deleteLater();
    const QByteArray body = reply->readAll();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    Q_EMIT busyChanged(false);

    if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
        QString message = errorOf(body);
        if (message.isEmpty()) {
            if (reply->error() == QNetworkReply::OperationCanceledError)
                message = tr("pas de réponse après %1 s").arg(m_timeoutMs / 1000);
            else if (status >= 300 && status < 400)
                message = tr("redirection refusée (vérifier ai.url)");
            else
                message = reply->errorString();
        }
        Q_EMIT failed(status > 0 ? tr("IA : erreur %1 : %2").arg(status).arg(message)
                                 : tr("IA : %1").arg(message));
        return;
    }
    if (m_kind == Kind::Models) {
        Q_EMIT modelsListed(modelsOf(body));
        return;
    }
    const QString content = contentOf(body);
    if (content.isEmpty())
        Q_EMIT failed(tr("IA : réponse vide ou illisible"));
    else
        Q_EMIT chatFinished(content);
}
