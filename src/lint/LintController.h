#pragma once

// Analyse l'onglet courant de chaque colonne avec son linter (LintTool), en arrière-plan : à
// l'ouverture, après une pause de frappe, à l'enregistrement. Le texte de l'éditeur est donné
// sur l'entrée standard, rien n'est écrit ; les problèmes sont posés sur l'éditeur (EditorTab::setProblems).
//
// Une analyse à la fois, la colonne active d'abord. Linter absent : rien ne se passe.
// Processus borné en mémoire, en calcul et en durée : la configuration d'un projet piégé
// peut lui faire lire /dev/zero ou un tube.

#include "lint/LintTool.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>

class EditorTab;
class EditorColumns;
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

    explicit LintController(EditorColumns *columns, QObject *parent = nullptr);
    ~LintController() override;

    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    // Linter de l'onglet courant ; vide : aucun pour ce langage, ou pas installé.
    QString toolName() const;
    // Dernier échec du linter sur l'onglet courant ; vide : aucun.
    QString error() const;

Q_SIGNALS:
    // Onglet courant changé, analyse finie ou en échec.
    void updated();

private:
    void track(EditorTab *editor);
    void onShownChanged();
    // Premier onglet montré qui attend une analyse ; nullptr : aucun.
    EditorTab *nextStale() const;
    void runNext();
    void schedule(EditorTab *editor, int delay);
    void run();
    void onFinished(QProcess *process, EditorTab *editor, LintTool::Id tool);
    void stop();

    EditorColumns *m_columns;
    QPointer<EditorTab> m_current;
    QTimer *m_timer;
    QTimer *m_timeout;
    QProcess *m_process = nullptr;   // enfant Qt ; analyse en cours
    QPointer<EditorTab> m_running;   // onglet analysé
    QSet<QObject *> m_stale;         // onglets changés depuis leur dernière analyse
    bool m_enabled = true;
    QHash<const QObject *, QString> m_errors;   // dernier échec par onglet
};
