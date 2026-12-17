#pragma once

// Enregistrement automatique des notes : peu après la dernière frappe, et tout de suite sur
// demande (bascule, fermeture, fenêtre quittée).
//
// Une note n'est jamais écrite par-dessus un changement venu d'ailleurs : si le fichier du
// disque n'est plus celui qu'on connaît (FileWatcher), elle attend que l'utilisateur
// choisisse dans le bandeau.

#include <QObject>

#include <functional>

class EditorTab;
class EditorTabs;
class FileWatcher;
class QTimer;

class NoteSaver : public QObject
{
    Q_OBJECT

public:
    static constexpr int Delay = 1000;   // ms après la dernière frappe

    // Suit les onglets présents et à venir (non propriétaire).
    NoteSaver(EditorTabs *tabs, const FileWatcher *watcher, QObject *parent = nullptr);

    // Faux : le cahier est passé ailleurs, ne plus rien écrire (NotebookClaim).
    void setGuard(std::function<bool()> guard) { m_guard = std::move(guard); }
    // Enregistre tout ce qui peut l'être ; faux s'il reste une note modifiée.
    bool flush();

Q_SIGNALS:
    // Avant un enregistrement demandé (pas celui de la minuterie, qui ne doit pas couper une
    // saisie) : porter dans les éditeurs ce qui ne l'est pas encore.
    void flushing();
    void failed(const QString &message);

private:
    bool save();
    void track(EditorTab *editor);
    bool canSave(const EditorTab *editor) const;

    EditorTabs *m_tabs;
    const FileWatcher *m_watcher;
    QTimer *m_timer;
    std::function<bool()> m_guard;
};
