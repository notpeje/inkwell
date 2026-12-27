#pragma once

// Panneau du terminal intégré, à droite des éditeurs : un seul shell, dans un QTermWidget
// (bibliothèque de QTerminal / LXQt).
//
// Créé au premier usage par TerminalPage, jamais au démarrage. Le shell n'est lancé que
// par start() ; quand il se termine (exit, ctrl-d), le QTermWidget est jeté et
// shellFinished() émis : le start() suivant en lance un neuf.
//
// Touches : les raccourcis de la fenêtre sont de portée fenêtre et voleraient ctrl-c,
// ctrl-w, ctrl-p… au shell. Un filtre sur l'affichage du terminal réclame donc
// (ShortcutOverride) toute frappe sans ctrl+shift, sauf les touches réservées (celles des
// commandes du terminal) : ctrl-shift-* reste à Inkwell (palette, ctrl-shift-f…).
// ctrl-shift-c / ctrl-shift-v copient et collent dans le terminal.
//
// Taille : QTermWidget coupe les lignes déjà affichées quand il rétrécit, et une bascule
// entre pages de droite fait passer le panneau par des largeurs quelconques, dont 0. Le
// terminal n'est donc pas dans un layout : il prend la taille du panneau une fois celle-ci
// stable, et jamais tant qu'il est caché.

#include "config/EditorSettings.h"
#include "config/TerminalSettings.h"
#include "editor/Theme.h"
#include "terminal/TerminalColorScheme.h"

#include <QKeySequence>
#include <QList>
#include <QWidget>

class QFont;
class QKeyEvent;
class QTermWidget;
class QTimer;

class TerminalPanel : public QWidget
{
    Q_OBJECT

public:
    explicit TerminalPanel(QWidget *parent = nullptr);
    ~TerminalPanel() override;

    // Lance le shell dans dir s'il ne tourne pas déjà (sinon ne fait rien).
    void start(const QString &dir);
    // Lance ce programme à la place d'un shell, sans passer par un shell. À sa fin, ce qu'il a
    // affiché reste lisible, jusqu'au lancement suivant.
    void startProgram(const QString &dir, const QString &program, const QStringList &args);
    // Demande au programme de s'arrêter, puis l'y oblige après StopDelay ms.
    void stop();
    static constexpr int StopDelay = 3000;
    bool isRunning() const { return m_term != nullptr && !m_ended; }
    // nullptr avant le premier lancement, et après la fin d'un shell.
    QTermWidget *terminal() const { return m_term; }

    // Police, couleurs et shell (le shell vaut pour le prochain lancement).
    void applySettings(const TerminalSettings &terminal, const EditorSettings &editor, const Theme &theme);
    // Touches laissées à la fenêtre même sans ctrl+shift (terminal:toggle…).
    void setReservedKeys(const QList<QKeySequence> &keys) { m_reserved = keys; }

    // Envoie « cd dir » au shell s'il attend à l'invite (aucune commande au premier plan).
    // false s'il ne tourne pas ou s'il est occupé, ou si dir contient un caractère de
    // contrôle : rien n'est envoyé.
    bool changeDir(const QString &dir);
    // Tape la commande et entrée, aux mêmes conditions (une saisie commencée est effacée).
    // Shell tout juste lancé : la commande attend l'invite dans le tty.
    bool run(const QString &command);
    // Faux si text contient un caractère de contrôle : tapé dans le terminal, il agirait
    // comme une touche (entrée, ctrl-c…), même entre apostrophes.
    static bool isSafeToType(const QString &text);
    // Chemin entre apostrophes pour le shell (' → '\'').
    static QString shellQuote(const QString &path);

    // Largeur à redonner au panneau quand on le remontre ; 0 : aucun shell ne tourne.
    int terminalWidth() const;

    void focusTerminal();
    // Vrai si le focus clavier est dans le terminal.
    bool hasTerminalFocus() const;
    void copy();
    void paste();

    // Programme lancé : réglage, sinon $SHELL, sinon /bin/bash.
    static QString shellProgram(const TerminalSettings &settings);
    // Schéma de couleurs : réglage, sinon fichier assorti au thème (TerminalColorScheme,
    // écrit dans dir), sinon DarkPastels (sombre) / BlackOnWhite (clair) s'il ne peut l'être.
    static QString colorScheme(const TerminalSettings &settings, const Theme &theme,
                               const QString &dir = TerminalColorScheme::defaultDir());
    static QFont font(const TerminalSettings &terminal, const EditorSettings &editor);
    // Vrai si la frappe doit aller au shell plutôt qu'aux raccourcis de la fenêtre.
    static bool keyGoesToShell(const QKeyEvent *event, const QList<QKeySequence> &reserved);

Q_SIGNALS:
    void shellFinished();
    // Le terminal affiche quelque chose : une commande a pu changer des fichiers.
    void outputReceived();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    // Terminal prêt à lancer, à la place d'un éventuel programme terminé.
    void create(const QString &dir);
    void launch();
    void dropTerminal();
    void watchExit();
    static constexpr int ExitDelay = 200;
    void applyLook();
    void fitTerminal();
    void onFinished();
    // Aucune commande au premier plan.
    bool isAtPrompt() const;

    QTermWidget *m_term = nullptr;   // enfant Qt du panneau
    QTimer *m_fitTimer;              // taille du panneau stable
    QWidget *m_display = nullptr;    // affichage du terminal (focus, filtre des touches)
    bool m_keepsOutput = false;      // startProgram : reste affiché après la fin
    bool m_ended = false;            // programme terminé, encore affiché
    bool m_hasOutput = false;        // le shell lancé a déjà affiché quelque chose
    QList<QKeySequence> m_reserved;
    TerminalSettings m_settings;
    EditorSettings m_editorSettings;
    Theme m_theme = Theme::dark();
};
