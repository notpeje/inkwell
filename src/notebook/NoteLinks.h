#pragma once

// Liens [[note]] dans l'éditeur d'une note : couleur (autre couleur si la note n'existe pas),
// ctrl-clic, et complétion après « [[ » et « # ».

#include "editor/Autocomplete.h"
#include "notebook/WikiLinks.h"

#include <QObject>

#include <optional>

class EditorTab;
class NoteIndex;
class QTimer;
struct Theme;

class NoteLinks : public QObject
{
    Q_OBJECT

public:
    // Indicateurs Scintilla (EditorTab::ProblemIndicator occupe 13 à 15).
    static constexpr int LinkIndicator = 18;
    static constexpr int MissingIndicator = 19;
    static constexpr int Delay = 150;                  // ms après la frappe
    static constexpr int MaxTextSize = 2 * 1024 * 1024;

    // Enfant de l'éditeur ; index : non propriétaire.
    NoteLinks(EditorTab *editor, NoteIndex *index);

    void setTheme(const Theme &theme);
    void refresh();
    // Lien sous le curseur, ou sous une position en octets.
    std::optional<WikiLinks::Link> linkAtCaret() const;
    std::optional<WikiLinks::Link> linkAt(long position) const;

Q_SIGNALS:
    void followRequested(const WikiLinks::Link &link);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    std::optional<Autocomplete::External> complete(const QString &before, const QString &after) const;
    bool isActive() const;
    QString note() const;

    EditorTab *m_editor;
    NoteIndex *m_index;
    QTimer *m_timer;
};
