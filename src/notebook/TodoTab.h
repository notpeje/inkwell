#pragma once

// Liste de tâches d'un onglet du cahier : une TodoPage posée sur l'éditeur de texte, qui garde
// le contenu du fichier .todo (JSON). Enregistrement automatique, conflits, copies de secours,
// session et renommage passent ainsi par l'éditeur, comme pour un dessin (DrawingTab).
//
// Fichier illisible comme liste : la page se retire et le texte reste modifiable.

#include <QObject>

class EditorTab;
class QTimer;
class Theme;
class TodoPage;

class TodoTab : public QObject
{
    Q_OBJECT

public:
    static constexpr int Delay = 200;   // ms entre un changement et le texte

    explicit TodoTab(EditorTab *editor);   // enfant de l'éditeur
    // Retire la page (onglet renommé) et détruit cet objet : l'éditeur reprend sa place.
    void remove();

    static QString suffix() { return QStringLiteral(".todo"); }
    static bool supports(const QString &path);
    // Liste de cet onglet, ou nullptr.
    static TodoTab *of(const EditorTab *editor);

    TodoPage *page() const { return m_page; }
    bool isActive() const;   // la page est affichée (fichier lisible)
    void setTheme(const Theme &theme);
    // Porte la liste dans le texte tout de suite.
    void sync();

Q_SIGNALS:
    void activeChanged();
    void message(const QString &text);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void read();    // texte → liste
    void write();   // liste → texte
    void setActive(bool active);

    EditorTab *m_editor;
    TodoPage *m_page;
    QTimer *m_readTimer;
    QTimer *m_writeTimer;
    bool m_syncing = false;
};
