#pragma once

// « IA : expliquer » et « IA : vérifier » : la sélection de l'éditeur est envoyée à l'IA,
// dont la réponse (Markdown) s'affiche dans une page à droite (AiResultView). Le code
// n'est jamais modifié.
//
// Vérifier cherche les bugs et les risques (logique, cas limites, erreurs à l'exécution,
// failles), pas le style ; les lignes sont envoyées numérotées comme dans l'éditeur, pour
// que la réponse cite les bons numéros.

#include "config/AiSettings.h"

#include <QJsonArray>
#include <QObject>

class AiClient;
class EditorTab;

class AiReviewer : public QObject
{
    Q_OBJECT

public:
    enum class Task { Explain, Check };

    // client : non propriétaire, partagé avec les autres commandes IA.
    explicit AiReviewer(AiClient *client, QObject *parent = nullptr);

    // Titre de la page : « Explication », « Vérification ».
    static QString title(Task task);
    // Lignes préfixées de leur numéro (« 12| »), à partir de firstLine (compté depuis 1).
    static QString numbered(const QString &code, int firstLine);
    // Conversation envoyée : consigne (système) puis fichier, langage et code.
    static QJsonArray buildMessages(Task task, const QString &fileName, const QString &language,
                                    const QString &code, int firstLine);

    // Lance la requête sur la sélection principale. false (et message()) si rien n'est
    // sélectionné, s'il y a plusieurs sélections ou si une requête est en cours.
    bool start(EditorTab *editor, const AiSettings &settings, Task task);
    bool isBusy() const { return m_pending; }

Q_SIGNALS:
    // Requête partie : titre et origine (« main.cpp, lignes 12 à 30 ») pour la page.
    void started(const QString &title, const QString &origin);
    // Réponse en Markdown.
    void answered(const QString &markdown);
    void failed(const QString &error);
    // Refus avant envoi, pour la barre d'état.
    void message(const QString &text);

private:
    AiClient *m_client;
    bool m_pending = false;
};
