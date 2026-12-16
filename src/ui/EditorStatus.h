#pragma once

// Partie de la barre d'état qui suit l'éditeur courant, comme la status-bar de Pulsar :
// à gauche le chemin du fichier (relatif au projet), à droite la position du curseur
// (et la sélection), les fins de ligne (clic : conversion LF / CRLF), l'encodage (clic : en changer) et le
// langage (clic : signal languageClicked, ctrl-shift-l). Sans éditeur : chemin vide, le
// reste masqué.
//
// Les éléments sont enfants de la barre d'état ; ceux de droite sont permanents (les
// messages temporaires ne couvrent que le chemin).

#include <Qsci/qsciscintilla.h>

#include <QObject>
#include <QPointer>

class EditorTab;
class QStatusBar;
class StatusItem;

class EditorStatus : public QObject
{
    Q_OBJECT

public:
    // Ajoute ses éléments à bar (à droite : à la suite des éléments permanents déjà là).
    explicit EditorStatus(QStatusBar *bar, QObject *parent = nullptr);

    // Éditeur suivi ; nullptr : rien à montrer.
    void setEditor(EditorTab *editor);
    EditorTab *editor() const { return m_editor; }
    // Dossier du projet, pour les chemins relatifs.
    void setProjectDir(const QString &dir);

    StatusItem *pathItem() const { return m_path; }
    StatusItem *cursorItem() const { return m_cursor; }
    StatusItem *eolItem() const { return m_eol; }
    StatusItem *encodingItem() const { return m_encoding; }
    StatusItem *languageItem() const { return m_language; }

    // « 12:34 » (ligne:colonne, comptées depuis 1, colonne en caractères), suivi de
    // « (2, 15) » pour une sélection (lignes, caractères) ou « (3 sélections) ».
    static QString cursorText(EditorTab *editor);
    static QString eolName(QsciScintilla::EolMode mode);
    // Chemin relatif au projet s'il y est, sinon absolu (~ pour le dossier personnel) ;
    // « sans titre » pour un chemin vide.
    static QString displayPath(const QString &path, const QString &projectDir);

    // Menu des encodages (clic sur l'encodage) : celui des prochains enregistrements.
    void showEncodingMenu();
    // Menu LF / CRLF sous les fins de ligne (créé à chaque clic).
    void showEolMenu();

Q_SIGNALS:
    void languageClicked();

protected:
    // Barre affichée alors qu'un message l'attendait déjà : cache le chemin dessous.
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void refreshAll();
    void refreshPath();
    void refreshCursor();
    void refreshEol();
    void refreshEncoding();
    void refreshLanguage();

    QStatusBar *m_bar;        // non propriétaire
    StatusItem *m_path;       // enfants de la barre d'état
    StatusItem *m_cursor;
    StatusItem *m_eol;
    StatusItem *m_encoding;
    StatusItem *m_language;
    QPointer<EditorTab> m_editor;
    QString m_projectDir;
};
