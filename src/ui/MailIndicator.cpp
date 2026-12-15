#include "ui/MailIndicator.h"

#include "mail/ImapClient.h"
#include "ui/ToolTip.h"

MailIndicator::MailIndicator(QWidget *parent)
    : StatusItem(parent)
{
    setTextFormat(Qt::PlainText);
    setClickable(true);
    setState(State::Unconfigured);
}

void MailIndicator::setSettings(const MailSettings &settings)
{
    if (settings == m_settings)
        return;
    m_settings = settings;
    // Page ouverte : elle se reconnecte, et le client donne la suite.
    setState(settings.isConfigured() ? State::Disconnected : State::Unconfigured);
}

void MailIndicator::setClient(ImapClient *client)
{
    connect(client, &ImapClient::linkChanged, this, [this](ImapClient::Link link) {
        switch (link) {
        case ImapClient::Link::Closed:
            setState(m_settings.isConfigured() ? State::Disconnected : State::Unconfigured);
            break;
        case ImapClient::Link::Connecting:
            setState(State::Connecting);
            break;
        case ImapClient::Link::Connected:
            setState(State::Connected);
            break;
        }
    });
    // Une commande refusée (dossier disparu…) laisse la connexion en place : pas un échec.
    connect(client, &ImapClient::failed, this, [this, client](const QString &error) {
        if (client->link() == ImapClient::Link::Closed && m_settings.isConfigured())
            setState(State::Error, error);
    });
}

void MailIndicator::setState(State state, const QString &error)
{
    m_state = state;
    const QString where = tr("Compte : %1\nServeur : %2").arg(m_settings.user, m_settings.host);
    const QString click = tr("Clic : ouvrir ou fermer les mails");
    QString tip;
    switch (state) {
    case State::Unconfigured:
        setText(tr("Mail ○"));
        tip = tr("Mails non configurés : section « mail » de config.json (host, user, password)");
        break;
    case State::Disconnected:
        setText(tr("Mail ○"));
        tip = tr("Non connecté : connexion seulement quand la page des mails est ouverte") + QLatin1Char('\n') + where
              + QLatin1Char('\n') + click;
        break;
    case State::Connecting:
        setText(tr("Mail …"));
        tip = tr("Connexion en cours") + QLatin1Char('\n') + where;
        break;
    case State::Connected:
        setText(tr("Mail ●"));
        tip = tr("Connecté") + QLatin1Char('\n') + where + QLatin1Char('\n') + click;
        break;
    case State::Error:
        setText(tr("Mail ✕"));
        tip = error + QLatin1Char('\n') + where + QLatin1Char('\n') + click;
        break;
    }
    setToolTip(ToolTip::plain(tip));
}
