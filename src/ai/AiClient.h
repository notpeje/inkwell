#pragma once

// Client d'une API compatible OpenAI (OpenAI, Mistral, Ollama, LM Studio…) : complétion de
// conversation (POST {url}/chat/completions) et liste des modèles (GET {url}/models), pour
// tester la connexion. Asynchrone, une requête à la fois.
//
// Le QNetworkAccessManager n'est créé qu'à la première requête (rien de chargé au
// démarrage). La clé d'API ne figure jamais dans les messages d'erreur.

#include "config/AiSettings.h"

#include <QJsonArray>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QUrl>

#include <memory>

class QNetworkAccessManager;

class AiClient : public QObject
{
    Q_OBJECT

public:
    // Délai par défaut d'une requête sans réponse (les modèles locaux peuvent être lents).
    static constexpr int DefaultTimeoutMs = 120000;

    explicit AiClient(QObject *parent = nullptr);
    ~AiClient() override;

    // base + "/" + path, slashs en trop retirés ; URL invalide si base n'est pas http(s).
    static QUrl endpoint(const QString &base, const QString &path);
    // Texte de la réponse d'une complétion (choices[0].message.content) ; vide si absent.
    static QString contentOf(const QByteArray &body);
    // Identifiants de la liste des modèles (data[].id).
    static QStringList modelsOf(const QByteArray &body);
    // Message d'erreur d'un corps JSON d'erreur ({"error": {"message": …}} ou
    // {"error": "…"}) ; vide si le corps n'en contient pas.
    static QString errorOf(const QByteArray &body);

    // Envoie la conversation (tableau de {role, content}). false si une requête est déjà en
    // cours ou si l'IA n'est pas configurée (failed() est alors émis).
    bool chat(const AiSettings &settings, const QJsonArray &messages);
    // Demande la liste des modèles : modelsListed() ou failed().
    bool listModels(const AiSettings &settings);
    // Abandonne la requête en cours, sans signal finished/failed.
    void cancel();

    bool isBusy() const { return m_reply != nullptr; }
    void setTimeout(int ms) { m_timeoutMs = ms; }

Q_SIGNALS:
    void busyChanged(bool busy);
    void chatFinished(const QString &content);
    void modelsListed(const QStringList &models);
    void failed(const QString &error);

private:
    enum class Kind { Chat, Models };

    QNetworkReply *send(const AiSettings &settings, const QString &path, const QByteArray *body);
    bool start(const AiSettings &settings, Kind kind, const QByteArray *body);
    void onFinished();

    std::unique_ptr<QNetworkAccessManager> m_network;
    QPointer<QNetworkReply> m_reply;
    Kind m_kind = Kind::Chat;
    int m_timeoutMs = DefaultTimeoutMs;
};
