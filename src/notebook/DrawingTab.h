#pragma once

// Dessin d'un onglet du cahier (fichier .excalidraw) : une DrawPage sur l'éditeur (PageTab).

#include "notebook/PageTab.h"

class DrawPage;

class DrawingTab : public PageTab
{
    Q_OBJECT

public:
    explicit DrawingTab(EditorTab *editor);

    static QString suffix() { return QStringLiteral(".excalidraw"); }
    static bool supports(const QString &path);
    // Dessin de cet onglet, ou nullptr.
    static DrawingTab *of(const EditorTab *editor);

    DrawPage *page() const { return m_page; }
    bool accepts(const QString &path) const override { return supports(path); }
    void setTheme(const Theme &theme) override;
    bool runCommand(const QString &id) override;

protected:
    QByteArray toJson() const override;
    bool fromJson(const QByteArray &json, QString *error) override;
    QString unreadable(const QString &error) const override;
    bool isBusy() const override;
    bool isTyping() const override;
    void finishInput() override;
    void interrupt() override;
    void aboutToShow() override;

private:
    DrawPage *m_page;   // enfant de l'éditeur
};
