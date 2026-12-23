#pragma once

// Liste de tâches d'un onglet du cahier (fichier .todo) : une TodoPage sur l'éditeur (PageTab).

#include "notebook/PageTab.h"

class TodoPage;

class TodoTab : public PageTab
{
    Q_OBJECT

public:
    explicit TodoTab(EditorTab *editor);

    static QString suffix() { return QStringLiteral(".todo"); }
    static bool supports(const QString &path);
    // Liste de cet onglet, ou nullptr.
    static TodoTab *of(const EditorTab *editor);

    TodoPage *page() const { return m_page; }
    bool accepts(const QString &path) const override { return supports(path); }
    void setTheme(const Theme &theme) override;
    bool runCommand(const QString &id) override;

protected:
    QByteArray toJson() const override;
    bool fromJson(const QByteArray &json, QString *error) override;
    QString unreadable(const QString &error) const override;

private:
    TodoPage *m_page;   // enfant de l'éditeur
};
