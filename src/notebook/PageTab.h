#pragma once

// Page posée sur l'éditeur de texte d'un onglet du cahier (dessin, liste de tâches…).
// L'éditeur garde le contenu du fichier (JSON) : enregistrement automatique, conflits, copies
// de secours, session et renommage passent ainsi par lui, comme pour une note.
//
// Cette base tient la page et le texte d'accord. Fichier illisible : la page se retire et le
// texte reste modifiable. Une nouvelle sorte de page dérive d'ici : lire, écrire, commandes.

#include <QObject>
#include <QString>

class EditorTab;
class QTimer;
class Theme;

class PageTab : public QObject
{
    Q_OBJECT

public:
    static constexpr int Delay = 200;   // ms entre un changement de la page et le texte

    // Page de cet onglet, ou nullptr.
    static PageTab *of(const EditorTab *editor);

    // Retire la page (onglet renommé) et détruit cet objet : l'éditeur reprend sa place.
    // Onglet fermé : rien à appeler, tout part avec lui.
    void remove();
    bool isActive() const;   // la page est affichée (fichier lisible)
    // Ce qui a empêché de lire le fichier ; vide : rien.
    QString problem() const { return m_problem; }
    // Porte la page dans le texte tout de suite, saisie en cours comprise.
    void sync();

    // Cette page convient à un fichier de ce nom.
    virtual bool accepts(const QString &path) const = 0;
    virtual void setTheme(const Theme &theme) = 0;
    // Commande de la fenêtre ; faux : pas pour cette page.
    virtual bool runCommand(const QString &id) = 0;

Q_SIGNALS:
    void activeChanged();
    void message(const QString &text);

protected:
    explicit PageTab(EditorTab *editor);   // enfant de l'éditeur

    // À appeler à la fin du constructeur dérivé : pose la page (enfant de l'éditeur) et lit le
    // texte. focus : widget qui reçoit le clavier.
    void install(QWidget *page, QWidget *focus);
    // À relier au signal de changement de la page.
    void pageChanged();

    virtual QByteArray toJson() const = 0;
    // Contenu de la page remplacé ; faux si json est illisible (error rempli).
    virtual bool fromJson(const QByteArray &json, QString *error) = 0;
    // Message montré quand le fichier est illisible.
    virtual QString unreadable(const QString &error) const = 0;
    // Geste en cours : le texte attend qu'il soit fini.
    virtual bool isBusy() const { return false; }
    // Saisie en cours, pas encore dans le contenu de la page.
    virtual bool isTyping() const { return false; }
    // Termine la saisie, avant d'écrire.
    virtual void finishInput() {}
    // Termine geste et saisie, avant de remplacer le contenu.
    virtual void interrupt() {}
    virtual void aboutToShow() {}

    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void read();    // texte → page
    void write();   // page → texte
    void setActive(bool active);

    EditorTab *m_editor;
    QWidget *m_page = nullptr;    // enfant de l'éditeur
    QWidget *m_focus = nullptr;
    QTimer *m_readTimer;
    QTimer *m_writeTimer;
    QString m_problem;
    bool m_syncing = false;
};
