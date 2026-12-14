#pragma once

// État de l'IA dans la barre d'état : « IA ○ » non configurée, « IA ● modèle » prête,
// « IA … » requête en cours, « IA ✕ » dernière requête en échec (message en infobulle).
// Aucun appel réseau au démarrage : un clic teste la connexion à la demande
// (GET {url}/models, modèle présent dans la liste).

#include "config/AiSettings.h"
#include "ui/StatusItem.h"

#include <QPointer>

class AiClient;

class AiIndicator : public StatusItem
{
    Q_OBJECT

public:
    enum class State { Unconfigured, Ready, Busy, Error };

    // client : non propriétaire (celui des commandes IA).
    explicit AiIndicator(AiClient *client, QWidget *parent = nullptr);

    // Config relue : l'état repart de « non configurée » ou « prête ».
    void setSettings(const AiSettings &settings);
    State state() const { return m_state; }
    QString lastError() const { return m_error; }

    // Test de connexion (clic) ; sans effet si non configurée ou requête en cours.
    void testConnection();

private:
    void onModels(const QStringList &models);
    void setState(State state, const QString &error = {});
    void refresh();

    QPointer<AiClient> m_client;
    AiSettings m_settings;
    State m_state = State::Unconfigured;
    QString m_error;
    bool m_testing = false;   // la requête en cours est notre test
};
