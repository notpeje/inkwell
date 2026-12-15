#pragma once

// État de la connexion mail dans la barre d'état, sur le modèle d'AiIndicator : « Mail ○ »
// non connectée (non configurée, ou page fermée), « Mail … » connexion en cours, « Mail ● »
// connectée, « Mail ✕ » dernière connexion en échec (message en infobulle).
//
// Il montre, il ne connecte pas : Inkwell n'est connecté que page des mails ouverte. Un clic
// (signal clicked de StatusItem) ouvre cette page.

#include "config/MailSettings.h"
#include "ui/StatusItem.h"

class ImapClient;

class MailIndicator : public StatusItem
{
    Q_OBJECT

public:
    enum class State { Unconfigured, Disconnected, Connecting, Connected, Error };

    explicit MailIndicator(QWidget *parent = nullptr);

    void setSettings(const MailSettings &settings);
    // Client suivi (celui de la page, créée à la première ouverture) ; non propriétaire.
    void setClient(ImapClient *client);
    State state() const { return m_state; }

private:
    void setState(State state, const QString &error = {});

    MailSettings m_settings;
    State m_state = State::Unconfigured;
};
