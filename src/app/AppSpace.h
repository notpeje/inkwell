#pragma once

// Une appli de la fenêtre (transferts, mail), affichée à la place du code ou du cahier et
// choisie dans la barre de gauche (AppBar). Créée au premier affichage.
//
// Les commandes de l'éditeur sont désactivées tant qu'une appli est affichée (MainWindow) :
// ses champs reçoivent donc toutes leurs touches, et elle pose elle-même ses raccourcis.

#include <QString>
#include <QWidget>

class Config;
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
    // Avant de fermer la fenêtre ; faux : l'utilisateur a annulé.
    virtual bool prepareClose() { return true; }
    virtual void focusMain() = 0;
    // Fichier enregistré dans un onglet du code.
    virtual void onFileSaved(const QString &path) { Q_UNUSED(path) }

    MenuButton *menuButton() const { return m_menuButton; }

Q_SIGNALS:
    void message(const QString &text);
    void errorOccurred(const QString &title, const QString &message);
    void openFileRequested(const QString &path);
    // Section de config.json à remplir.
    void settingsRequested(const QString &section);
    // Pastille sur l'icône de l'appli ; 0 : aucune.
    void badgeChanged(int count);

private:
    MenuButton *m_menuButton;   // enfant Qt, placé par l'appli
};
