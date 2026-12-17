#pragma once

// Rend au système la mémoire libérée par les onglets fermés : la bibliothèque C la garde sinon
// pour elle, et la fenêtre paraît grossir toute la journée. Un peu après la dernière fermeture,
// pour ne rien ralentir.

#include <QObject>

class EditorTabs;
class QTimer;

class MemoryTrimmer : public QObject
{
    Q_OBJECT

public:
    static constexpr int Delay = 2000;   // ms

    explicit MemoryTrimmer(QObject *parent = nullptr);

    // Onglets suivis ; leur disparition (cahier rendu) compte comme une fermeture.
    void watch(EditorTabs *tabs);
    void schedule();

Q_SIGNALS:
    void trimmed();

private:
    void trim();

    QTimer *m_timer;   // enfant Qt
};
