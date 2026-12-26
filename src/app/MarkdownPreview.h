#pragma once

// Aperçu Markdown du code (markdown-preview:toggle) : page de droite, créée au premier
// usage, qui suit l'onglet Markdown courant et se ferme avec lui.

#include "app/MessageTime.h"

#include <QObject>

class Config;
class EditorTab;
class EditorColumns;
class MarkdownView;
class SidePages;
class Theme;

class MarkdownPreview : public QObject
{
    Q_OBJECT

public:
    MarkdownPreview(const Config *config, EditorColumns *columns, SidePages *pages, QObject *parent = nullptr);

    MarkdownView *view() const { return m_view; }   // nullptr avant le premier usage
    void setProjectDir(const QString &dir) { m_projectDir = dir; }
    void applyTheme(const Theme &theme);
    void toggle();

Q_SIGNALS:
    void message(const QString &text, MessageTime time);

private:
    MarkdownView *ensureView();
    void close();
    void follow(EditorTab *current);

    const Config *m_config;
    EditorColumns *m_columns;
    SidePages *m_pages;
    MarkdownView *m_view = nullptr;
    QString m_projectDir;
};
