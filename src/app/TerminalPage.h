#pragma once

// Terminal à droite des éditeurs, créé au premier usage : montrer, cacher, passer le focus,
// exécuter le script d'un onglet.

#include "app/MessageTime.h"

#include <QObject>

class Config;
class EditorTab;
class EditorColumns;
class KeymapManager;
class SidePages;
class TerminalPanel;

class TerminalPage : public QObject
{
    Q_OBJECT

public:
    TerminalPage(const Config *config, const KeymapManager *keymap, EditorColumns *columns, SidePages *pages,
                 QObject *parent = nullptr);

    TerminalPanel *panel() const { return m_panel; }   // nullptr avant le premier usage
    bool hasFocus() const;
    void applySettings();
    // terminal:toggle : montre le terminal et lui donne le focus, ou le cache.
    // dir : dossier d'un shell neuf (vide : dossier personnel).
    void toggle(const QString &dir);
    // terminal:focus : de l'éditeur au terminal (montré au besoin), et retour.
    void toggleFocus(const QString &dir);
    // script:run : enregistre le script de l'onglet courant s'il le faut, puis l'exécute
    // depuis son dossier. dir : comme toggle.
    void runScript(const QString &projectDir, const QString &dir);
    // Un shell déjà lancé suit le dossier ouvert, s'il attend à l'invite.
    void changeDir(const QString &dir);

Q_SIGNALS:
    void message(const QString &text, MessageTime time);
    void outputReceived();
    void editorFocusRequested();

private:
    TerminalPanel *ensurePanel();
    void show(const QString &dir);
    bool checkScript(const EditorTab *editor);   // faux (et message) : ni Python ni Bash

    const Config *m_config;
    const KeymapManager *m_keymap;
    EditorColumns *m_columns;
    SidePages *m_pages;
    TerminalPanel *m_panel = nullptr;
};
