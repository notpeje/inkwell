#pragma once

// Réécrit des notes sans les ouvrir : liens qui suivent un renommage, propriété changée dans
// le tableau. Une note ouverte est modifiée dans son onglet, annulable.

#include "notebook/NoteIndex.h"

#include <QObject>
#include <QString>

#include <functional>
#include <optional>

class EditorTabs;
class NoteSaver;

class NoteRewriter : public QObject
{
    Q_OBJECT

public:
    NoteRewriter(NoteIndex *notes, EditorTabs *tabs, NoteSaver *saver, QObject *parent = nullptr);

    // Faux : le cahier n'est plus à cette fenêtre, ne rien écrire.
    void setGuard(std::function<bool()> guard) { m_guard = std::move(guard); }
    // Fichier ou dossier renommé : les liens qui y menaient suivent.
    void updateLinks(const QString &from, const QString &to);
    // file : chemin relatif au cahier.
    bool setProperty(const QString &file, const QString &key, const QString &value);

Q_SIGNALS:
    void message(const QString &text);
    void errorOccurred(const QString &title, const QString &text);

private:
    // Nouveau texte d'une note, ou rien pour renoncer.
    using Change = std::function<std::optional<QString>(const QString &)>;
    bool rewrite(const QString &note, const Change &change);

    NoteIndex *m_notes;
    EditorTabs *m_tabs;
    NoteSaver *m_saver;
    std::function<bool()> m_guard;
};
