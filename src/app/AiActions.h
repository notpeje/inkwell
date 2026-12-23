#pragma once

// Commandes de l'IA sur le code : commenter la sélection, l'expliquer, la vérifier (réponse
// dans une page de droite). Tout est créé au premier usage.

#include "ai/AiReviewer.h"
#include "app/MessageTime.h"

#include <QObject>

class AiClient;
class AiCommenter;
class AiResultView;
class Config;
class EditorTab;
class SidePages;
class Theme;

class AiActions : public QObject
{
    Q_OBJECT

public:
    AiActions(const Config *config, AiClient *client, SidePages *pages, QObject *parent = nullptr);

    // Faux (et message) si la section ai de config.json est incomplète.
    bool checkConfigured();
    // editor : nullptr accepté (rien à faire).
    void comment(EditorTab *editor);
    void review(EditorTab *editor, AiReviewer::Task task);
    void applyTheme(const Theme &theme);

    // nullptr avant le premier usage.
    AiCommenter *commenter() const { return m_commenter; }
    AiReviewer *reviewer() const { return m_reviewer; }
    AiResultView *resultView() const { return m_result; }

Q_SIGNALS:
    void message(const QString &text, MessageTime time);

private:
    AiResultView *ensureResult();

    const Config *m_config;
    AiClient *m_client;
    SidePages *m_pages;
    AiCommenter *m_commenter = nullptr;
    AiReviewer *m_reviewer = nullptr;
    AiResultView *m_result = nullptr;
};
