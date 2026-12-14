#pragma once

// Réglages de l'IA (API compatible OpenAI) lus dans la section « ai » de config.json.
// Les valeurs ci-dessous sont les défauts (fichier absent, clé absente ou invalide).

#include <QString>

struct AiSettings
{
    QString url = QStringLiteral("https://api.openai.com/v1");   // base, sans /chat/completions
    QString model;    // vide : IA non configurée
    QString apiKey;   // vide : pas d'en-tête Authorization (Ollama, LM Studio…)

    bool isConfigured() const { return !url.isEmpty() && !model.isEmpty(); }

    bool operator==(const AiSettings &) const = default;
};
