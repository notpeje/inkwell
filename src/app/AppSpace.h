#pragma once

// Une appli de la fenêtre (agents), affichée à la place du code ou du cahier et
// choisie dans la barre de gauche (AppBar). Créée au premier affichage.
//
// Les commandes de l'éditeur sont désactivées tant qu'une appli est affichée (MainWindow),
// sauf celles qu'elle accepte pour ses propres onglets.

#include <QKeySequence>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QWidget>

class Config;
class EditorTabs;
class FindBar;
class MenuButton;
class QMenu;
class Theme;

class AppSpace : public QWidget
{
    Q_OBJECT

public:
    // menu : menu de la fenêtre (non propriétaire).
    explicit AppSpace(QMenu *menu, QWidget *parent = nullptr);

    virtual QString title() const = 0;
    // Réglages relus et thème de la fenêtre ; aussi appelé une fois à la création.
    virtual void applySettings(const Config &config, const Theme &theme) = 0;
    // Avant de fermer la fenêtre ; faux : l'utilisateur a annulé. Ne fait que demander : la
    // suite de la fermeture peut encore être annulée.
    virtual bool prepareClose() { return true; }
    // Fermeture certaine.
    virtual void finishClose() {}
    virtual void focusMain() = 0;
    // Onglets et barre de recherche de l'appli, si elle en a : les commandes d'édition qu'elle
    // accepte (supports) s'y appliquent.
    virtual EditorTabs *tabs() const { return nullptr; }
    virtual FindBar *findBar() const { return nullptr; }
    virtual bool supports(const QString &command) const { Q_UNUSED(command) return false; }
    // Touches de la fenêtre : retirées des éditeurs ; à laisser passer depuis un terminal.
    virtual void setReservedKeys(const QList<QKeySequence> &editor, const QList<QKeySequence> &terminal)
    {
        Q_UNUSED(editor)
        Q_UNUSED(terminal)
    }

    MenuButton *menuButton() const { return m_menuButton; }

Q_SIGNALS:
    void message(const QString &text);
    void errorOccurred(const QString &title, const QString &message);
    // Dossier à ouvrir comme projet dans le code.
    void openFolderRequested(const QString &dir);
    // Dossiers de chaque agent, à écrire dans config.json.
    void foldersChanged(const QMap<QString, QStringList> &folders);
    // Onglet courant, son nom ou son état.
    void currentEditorChanged();
    // Pastille sur l'icône de l'appli ; 0 : aucune.
    void badgeChanged(int count);

private:
    MenuButton *m_menuButton;   // enfant Qt, placé par l'appli
};
