#pragma once

// Analyse l'onglet courant avec son linter (LintTool), en arrière-plan : à l'ouverture, après
// une pause de frappe, à l'enregistrement. Le texte de l'éditeur est donné sur l'entrée
// standard, rien n'est écrit ; les problèmes sont posés sur l'éditeur (EditorTab::setProblems).
//
// Une analyse à la fois, la nouvelle remplace l'ancienne. Linter absent : rien ne se passe.
// Processus borné en mémoire, en calcul et en durée : la configuration d'un projet piégé
// peut lui faire lire /dev/zero ou un tube.

#include "lint/LintTool.h"

#include <QObject>
#include <QPointer>
#include <QSet>

class EditorTab;
class EditorTabs;
class QProcess;
class QTimer;

class LintController : public QObject
{
    Q_OBJECT

public:
    static constexpr int TypingDelay = 700;               // ms
    static constexpr int Timeout = 15000;                 // ms
    static constexpr int MaxTextSize = 1024 * 1024;       // au-delà : pas d'analyse
    static constexpr quint64 MaxMemory = 2ULL << 30;      // espace d'adressage du linter

    explicit LintController(EditorTabs *tabs, QObject *parent = nullptr);
    ~LintController() override;

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    // Linter de l'onglet courant ; vide : aucun pour ce langage, ou pas installé.
    QString toolName() const;
    // Dernier échec du linter sur l'onglet courant ; vide : aucun.
    QString error() const { return m_error; }

Q_SIGNALS:
    // Onglet courant changé, analyse finie ou en échec.
    void updated();

private:
    void track(EditorTab *editor);
    void onCurrentChanged(EditorTab *editor);
    void schedule(EditorTab *editor, int delay);
    void run();
    void onFinished(QProcess *process, EditorTab *editor, LintTool::Id tool);
    void stop();

    EditorTabs *m_tabs;
    QPointer<EditorTab> m_current;
    QTimer *m_timer;
    QTimer *m_timeout;
    QProcess *m_process = nullptr;   // enfant Qt ; analyse en cours
    QSet<QObject *> m_stale;         // onglets changés depuis leur dernière analyse
    bool m_enabled = true;
    QString m_error;
};
