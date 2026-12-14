#include "ui/AiIndicator.h"

#include "ai/AiClient.h"

AiIndicator::AiIndicator(AiClient *client, QWidget *parent)
    : StatusItem(parent)
    , m_client(client)
{
    setTextFormat(Qt::PlainText);
    setClickable(true);
    connect(this, &StatusItem::clicked, this, &AiIndicator::testConnection);
    connect(client, &AiClient::busyChanged, this, [this](bool busy) {
        if (busy)
            setState(State::Busy);
        else if (m_state == State::Busy)
            setState(m_settings.isConfigured() ? State::Ready : State::Unconfigured);
    });
    connect(client, &AiClient::chatFinished, this, [this] { setState(State::Ready); });
    connect(client, &AiClient::modelsListed, this, &AiIndicator::onModels);
    connect(client, &AiClient::failed, this, [this](const QString &error) {
        m_testing = false;
        if (m_settings.isConfigured())
            setState(State::Error, error);
    });
    refresh();
}

void AiIndicator::setSettings(const AiSettings &settings)
{
    if (settings == m_settings && m_state != State::Unconfigured)
        return;
    m_settings = settings;
    if (m_client && m_client->isBusy())
        setState(State::Busy);
    else
        setState(settings.isConfigured() ? State::Ready : State::Unconfigured);
}

void AiIndicator::testConnection()
{
    if (!m_client || m_client->isBusy() || !m_settings.isConfigured())
        return;
    m_testing = true;
    m_client->listModels(m_settings);
}

void AiIndicator::onModels(const QStringList &models)
{
    if (!m_testing)
        return;
    m_testing = false;
    // Liste vide : certains serveurs ne la donnent pas ; la connexion, elle, marche.
    if (!models.isEmpty() && !models.contains(m_settings.model))
        setState(State::Error, tr("IA : modèle « %1 » inconnu du serveur").arg(m_settings.model));
    else
        setState(State::Ready);
}

void AiIndicator::setState(State state, const QString &error)
{
    m_state = state;
    m_error = state == State::Error ? error : QString();
    refresh();
}

void AiIndicator::refresh()
{
    const QString where = tr("Modèle : %1\nAdresse : %2").arg(m_settings.model, m_settings.url);
    const QString click = tr("Clic : tester la connexion");
    switch (m_state) {
    case State::Unconfigured:
        setText(tr("IA ○"));
        setToolTip(tr("IA non configurée : section « ai » de config.json (url, model, apiKey)"));
        break;
    case State::Ready:
        setText(tr("IA ● %1").arg(m_settings.model));
        setToolTip(where + QLatin1Char('\n') + click);
        break;
    case State::Busy:
        setText(tr("IA …"));
        setToolTip(where + QLatin1Char('\n') + tr("Requête en cours"));
        break;
    case State::Error:
        setText(tr("IA ✕ %1").arg(m_settings.model));
        setToolTip(m_error + QLatin1Char('\n') + where + QLatin1Char('\n') + click);
        break;
    }
}
