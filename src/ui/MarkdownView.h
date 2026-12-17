#pragma once

// Aperçu Markdown, à droite des éditeurs (ctrl-shift-m, comme Pulsar) : suit l'onglet
// Markdown courant et sa frappe. Clic sur un lien : fichier du projet dans un onglet, titre
// de la page, adresse web ou courriel dans l'application du bureau. Rien n'est calculé tant
// que la page est cachée. Échap : ferme la page.

#include <QPointer>
#include <QWidget>

#include <functional>

class EditorTab;
class MarkdownBrowser;
class PanelHeader;
class QTimer;
class QUrl;
struct Theme;

class MarkdownView : public QWidget
{
    Q_OBJECT

public:
    static constexpr int MaxTextSize = 2 * 1024 * 1024;   // au-delà : pas d'aperçu

    explicit MarkdownView(QWidget *parent = nullptr);

    static bool supports(const EditorTab *editor);
    void setTheme(const Theme &theme);
    // Onglet montré et dossier du projet (vide, ou fichier ailleurs : dossier du fichier).
    void setEditor(EditorTab *editor, const QString &projectDir);
    EditorTab *editor() const { return m_editor; }
    // Texte transformé avant l'affichage (liens [[note]] du cahier).
    using Filter = std::function<QString(const QString &text, const QString &path)>;
    void setFilter(Filter filter) { m_filter = std::move(filter); }
    void refresh();
    // Sans croix : page toujours ouverte (cahier).
    void setClosable(bool closable);

    QString summary() const;
    MarkdownBrowser *browser() const { return m_browser; }

Q_SIGNALS:
    void closeRequested();
    void openRequested(const QString &path);
    void externalRequested(const QUrl &url);
    void message(const QString &text);

private:
    void onLink(const QUrl &url);

    PanelHeader *m_header;   // enfants Qt
    MarkdownBrowser *m_browser;
    QTimer *m_timer;
    QPointer<EditorTab> m_editor;
    QString m_projectDir;
    QString m_baseDir;
    QString m_rootDir;
    Filter m_filter;
};
