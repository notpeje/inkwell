#pragma once

// Relie les onglets à la surveillance du disque (FileWatcher) et au bandeau DiskChangeBar.
//
// - Chaque fichier ouvert est surveillé ; sa référence est refaite à chaque enregistrement
//   (nos propres écritures ne déclenchent donc rien) et suit « enregistrer sous ».
// - Fichier changé sur le disque, sans modification dans l'éditeur : rechargé aussitôt
//   (annulable). Avec des modifications : état « Changed », le bandeau propose de
//   recharger ou de garder sa version. Si le disque a justement le texte de l'éditeur,
//   l'éditeur redevient simplement « non modifié ».
// - Fichier supprimé : état « Removed » (onglet marqué, bandeau : enregistrer ou fermer) ;
//   réapparu à l'identique : retour à la normale ; réapparu différent : traité comme changé.

#include <QHash>
#include <QObject>
#include <QString>

class DiskChangeBar;
class EditorTab;
class EditorColumns;
class FileWatcher;

class FileSyncController : public QObject
{
    Q_OBJECT

public:
    FileSyncController(EditorColumns *columns, DiskChangeBar *bar, QObject *parent = nullptr);

    FileWatcher *watcher() const { return m_watcher; }

    // Actions du bandeau.
    void reload(EditorTab *editor);
    void keepMine(EditorTab *editor);

Q_SIGNALS:
    // Information pour la barre d'état (« x rechargé »).
    void message(const QString &text);
    // Un fichier ouvert a changé ou disparu sur le disque.
    void diskChanged();
    void errorOccurred(const QString &title, const QString &message);

private:
    void track(EditorTab *editor);
    // Fait suivre à editor le chemin path (vide : plus rien) et refait la référence.
    void follow(EditorTab *editor, const QString &path);
    // Plus suivi par cet onglet : surveillance arrêtée si aucun autre ne montre ce fichier.
    void leave(const QString &path);
    void onFileChanged(const QString &path);
    void onFileRemoved(const QString &path);
    void onFileRestored(const QString &path);

    EditorColumns *m_columns;
    DiskChangeBar *m_bar;
    FileWatcher *m_watcher;   // enfant Qt
    QHash<QObject *, QString> m_paths;   // éditeur suivi → chemin surveillé
};
