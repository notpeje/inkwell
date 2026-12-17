#pragma once

// Dessin d'un onglet du cahier : une page de dessin posée sur l'éditeur de texte, qui garde le
// contenu du fichier .excalidraw (JSON). Enregistrement automatique, conflits, copies de
// secours, session et renommage passent ainsi par l'éditeur, comme pour une note.
//
// Fichier illisible comme dessin : la page se retire et le texte reste modifiable.

#include <QObject>

class DrawPage;
class EditorTab;
class QTimer;
class Theme;

class DrawingTab : public QObject
{
    Q_OBJECT

public:
    static constexpr int Delay = 200;   // ms entre un geste et le texte

    explicit DrawingTab(EditorTab *editor);   // enfant de l'éditeur
    // Retire le dessin (onglet renommé en note) et détruit cet objet : l'éditeur reprend sa
    // place. Onglet fermé : rien à appeler, tout part avec lui.
    void remove();

    static QString suffix() { return QStringLiteral(".excalidraw"); }
    static bool supports(const QString &path);
    // Dessin de cet onglet, ou nullptr.
    static DrawingTab *of(const EditorTab *editor);

    DrawPage *page() const { return m_page; }
    // Le dessin est affiché (fichier lisible).
    bool isActive() const;
    void setTheme(const Theme &theme);
    // Porte le dessin dans le texte tout de suite, saisie en cours comprise.
    void sync();

Q_SIGNALS:
    void activeChanged();
    void message(const QString &text);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void read();    // texte → dessin
    void write();   // dessin → texte
    void setActive(bool active);

    EditorTab *m_editor;
    DrawPage *m_page;
    QTimer *m_readTimer;
    QTimer *m_writeTimer;
    bool m_syncing = false;
};
