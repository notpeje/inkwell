#pragma once

// Le cahier dans la fenêtre : son dossier, le verrou entre fenêtres, sa création, sa
// fermeture, l'export et l'import. La fenêtre le branche sur ses commandes (created) et
// l'affiche (showRequested).

#include "app/MessageTime.h"
#include "notebook/NotebookClaim.h"

#include <QObject>
#include <QPointer>
#include <QString>

#include <memory>

class Config;
class NotebookLocator;
class NotebookSpace;
class NotebookTransfer;
class QMenu;
class QStackedWidget;

class NotebookHost : public QObject
{
    Q_OBJECT

public:
    // menu : celui de la fenêtre ; spaces : où poser le cahier ; window : parent des dialogues.
    NotebookHost(Config *config, QMenu *menu, QStackedWidget *spaces, QWidget *window);
    ~NotebookHost() override;

    NotebookSpace *space() const;   // nullptr tant qu'il n'est pas ouvert
    bool isShown() const;
    bool isPending() const;   // demandé à une autre fenêtre
    NotebookLocator *locator() const { return m_locator.get(); }
    NotebookTransfer *transfer() const { return m_transfer; }

    // Trouve le dossier et demande le cahier ; l'affiche tout de suite, ou quand la fenêtre
    // qui le tient l'a rendu.
    void open();
    // Cahier repris d'office par une autre fenêtre : l'abandonne ici, et renvoie faux.
    bool checkHeld();
    // Fenêtre fermée : une autre peut le prendre.
    void release();

    void exportNotebook();
    void importNotebook();
    // Cahier exporté (.tar.gpg) à mettre à la place du cahier, après questions.
    void importNotebook(const QString &file);

Q_SIGNALS:
    // Cahier créé, pas encore rempli : à régler et à brancher.
    void created(NotebookSpace *space);
    // Il va être détruit : à débrancher, et à remplacer s'il est affiché.
    void closing(NotebookSpace *space);
    void showRequested();
    // Dossier retenu à l'instant dans config.json : à relire, avant le retour du signal.
    void configWritten();
    void message(const QString &text, MessageTime time);
    void errorOccurred(const QString &title, const QString &text);

private:
    void create();
    void drop();
    void destroySpace();
    // Une autre fenêtre demande le cahier : enregistré et fermé, ou gardé (faux).
    bool yield();
    // Une autre fenêtre l'a repris d'office (celle-ci ne répondait plus).
    void lose();
    void refused(NotebookClaim::Refusal reason);
    // Écritures permises : cahier tenu.
    bool canWrite();
    // Dossier du verrou entre fenêtres, dans le cahier.
    QString lockDir() const;

    Config *m_config;
    QMenu *m_menu;
    QStackedWidget *m_spaces;
    std::unique_ptr<NotebookLocator> m_locator;
    NotebookClaim *m_claim;
    NotebookTransfer *m_transfer;   // export et import chiffrés
    QPointer<NotebookSpace> m_space;    // enfant de m_spaces
    QString m_dir;                  // cahier demandé ou ouvert
    bool m_busy = false;            // import en cours
};
