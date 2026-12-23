#pragma once

// Réécriture d'une note par l'IA : demande (AiNoteWriter) et proposition à droite de la note
// (AiProposalView), acceptée ou refusée. Une à la fois, tout est créé au premier usage.

#include "config/AiSettings.h"
#include "editor/Theme.h"

#include <QObject>
#include <QString>

class AiClient;
class AiNoteWriter;
class AiProposalView;
class EditorTab;
class NoteTemplates;
class SidePages;

class NoteAiPage : public QObject
{
    Q_OBJECT

public:
    // dir : dossier du cahier ; templates : non propriétaire.
    NoteAiPage(const QString &dir, const NoteTemplates *templates, SidePages *pages, QObject *parent = nullptr);

    AiProposalView *view() const { return m_view; }     // nullptr avant le premier usage
    AiNoteWriter *writer() const { return m_writer; }   // idem
    // Page ouverte (attente, proposition ou erreur).
    bool isOpen() const;
    // Note en cours de réécriture.
    EditorTab *editor() const;

    // client : non propriétaire. draft : rédige la fiche d'après le texte collé ; modèle
    // d'après « type: », sinon d'après le dossier.
    void start(EditorTab *editor, AiClient *client, const AiSettings &settings, bool draft);
    // accepted : la proposition remplace la note ; sinon elle est oubliée.
    void close(bool accepted);
    void applyTheme(const Theme &theme);

Q_SIGNALS:
    void message(const QString &text);
    // Page montrée : sa place et sa largeur sont à faire.
    void opened(QWidget *page);
    // editor : note réécrite (nullptr : fermée) ; hadFocus : le focus était dans la page.
    void closed(EditorTab *editor, bool hadFocus);

private:
    void ensureWriter(AiClient *client);
    void ensureView();
    // Modèle de la note ; vide : aucun.
    QString templateFor(const EditorTab *editor, bool draft) const;

    QString m_dir;
    const NoteTemplates *m_templates;
    SidePages *m_pages;
    AiProposalView *m_view = nullptr;
    AiNoteWriter *m_writer = nullptr;
    Theme m_theme;
};
