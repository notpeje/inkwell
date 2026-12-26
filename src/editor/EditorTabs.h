#pragma once

// Zone d'édition à onglets : un EditorTab par fichier, sans doublon, indicateur « ● »
// de modification, confirmations avant de fermer un fichier modifié.
//
// Les dialogues (choix du nom, confirmation) passent par des fonctions remplaçables,
// pour que les tests n'ouvrent aucune fenêtre. Les erreurs sont signalées par
// errorOccurred : c'est la fenêtre qui les affiche.

#include "config/EditorSettings.h"
#include "editor/TextEncoding.h"
#include "editor/Theme.h"

#include <QPointer>
#include <QTabWidget>

#include <functional>

class EditorTab;
class QAction;
class SnippetLibrary;

class EditorTabs : public QTabWidget
{
    Q_OBJECT

public:
    enum class CloseChoice { Save, Discard, Cancel };
    using CloseAsker = std::function<CloseChoice(EditorTab *)>;
    using PathAsker = std::function<QString(EditorTab *)>;   // vide : annulé

    explicit EditorTabs(QWidget *parent = nullptr);

    // Rouvre un texte sauvegardé (copie de secours) : modifié, non enregistré. path vide, ou
    // illisible, ou déjà ouvert avec d'autres modifications : onglet sans titre.
    EditorTab *openRecovered(const QString &path, const QString &text, TextEncoding::Id encoding);
    // Ouvre un fichier, ou active son onglet s'il est déjà ouvert. nullptr si échec.
    EditorTab *openFile(const QString &path);
    // Nouvel onglet sans titre.
    EditorTab *newFile();

    // Widget à gauche des onglets (bouton ☰) ; nullptr : aucun. Non propriétaire.
    void setLeadingWidget(QWidget *widget);

    EditorTab *editorAt(int index) const;
    EditorTab *currentEditor() const;
    EditorTab *findEditor(const QString &path) const;
    QList<EditorTab *> editors() const;

    // Enregistre ; un onglet sans titre demande un nom. false si échec ou annulation.
    bool save(EditorTab *editor);
    bool saveAs(EditorTab *editor);

    // Ferme l'onglet, après confirmation s'il est modifié. false si annulé.
    bool closeTab(int index);
    bool closeCurrentTab();
    // Demande quoi faire de chaque fichier modifié (fermeture de la fenêtre).
    // Ne ferme rien ; false si l'utilisateur annule ou si un enregistrement échoue.
    bool confirmCloseAll();

    // Onglet suivant / précédent, en boucle.
    void showNextTab();
    void showPreviousTab();

    // Onglets dans l'ordre d'utilisation, comme ctrl-tab de Pulsar : tant que ctrl reste
    // enfoncé, chaque appel descend (ou remonte) dans la liste figée au premier appel ;
    // au relâchement de ctrl (ou endRecentCycle), l'onglet atteint passe en tête.
    void showNextRecentTab();
    void showPreviousRecentTab();
    void endRecentCycle();
    // Éditeurs du plus récemment utilisé au plus ancien.
    QList<EditorTab *> recentEditors() const;

    // Un éditeur change de colonne (EditorColumns) : rendu tel quel, puis adopté et mis devant.
    // Le texte, l'historique et le curseur le suivent ; editorOpened n'est pas émis.
    void releaseEditor(EditorTab *editor);
    void adoptEditor(EditorTab *editor);
    // Tous les éditeurs de l'espace (mots proposés, fichier déjà ouvert à côté) ; ceux d'ici
    // par défaut.
    void setAllEditors(std::function<QList<EditorTab *>()> all) { m_allEditors = std::move(all); }
    // Réglages, touches, snippets et actions d'une autre colonne.
    void copySettings(const EditorTabs &other);

    // Réglages et thème des éditeurs ouverts et à venir.
    void applySettings(const EditorSettings &settings, const Theme &theme);
    // Touches des commandes de la fenêtre, retirées de Scintilla (EditorTab::setReservedKeys).
    void setReservedKeys(const QList<QKeySequence> &keys);

    // Snippets des éditeurs ouverts et à venir (non propriétaire, tenue par la fenêtre).
    void setSnippetLibrary(const SnippetLibrary *library);
    // Actions du clic droit des éditeurs ouverts et à venir (EditorTab::setContextActions).
    void setContextActions(const QList<QAction *> &actions);

    // Enregistrement automatique (cahier) : « ● » seulement s'il est suspendu (fichier changé
    // ou supprimé sur le disque).
    void setAutoSaved(bool autoSaved) { m_autoSaved = autoSaved; }
    // Dossier proposé par « Enregistrer sous » pour un fichier sans titre.
    void setDefaultDir(const QString &dir) { m_defaultDir = dir; }
    void setCloseAsker(CloseAsker asker) { m_askClose = std::move(asker); }
    void setPathAsker(PathAsker asker) { m_askPath = std::move(asker); }

protected:
    // Relâchement de ctrl pendant un parcours ctrl-tab (filtre posé sur l'application).
    bool eventFilter(QObject *watched, QEvent *event) override;

Q_SIGNALS:
    // Éditeur courant changé, ou son nom / son état modifié (titre de la fenêtre).
    void currentEditorChanged(EditorTab *editor);
    void errorOccurred(const QString &title, const QString &message);
    // Avant de fermer un onglet, et de demander quoi en faire s'il est modifié.
    void editorClosing(EditorTab *editor);
    // Un fichier a été écrit sur le disque (rechargement de config.json).
    void fileSaved(const QString &path);
    // Nouvel onglet (fichier ouvert ou sans titre), déjà ajouté.
    void editorOpened(EditorTab *editor);
    // Fichier demandé, nouvel onglet ou déjà ouvert : il est maintenant devant.
    void fileShown(EditorTab *editor);

private:
    QPointer<QWidget> m_leading;
    EditorTab *addEditor(EditorTab *editor);
    // Réglages, signaux et onglet d'un éditeur nouveau ou venu d'une autre colonne.
    void attach(EditorTab *editor);
    void updateTabText(EditorTab *editor);
    // Confirmation pour un fichier modifié ; true si on peut le fermer.
    bool confirmClose(EditorTab *editor);
    CloseChoice defaultAskClose(EditorTab *editor);
    QString defaultAskPath(EditorTab *editor);

    void showRecentTab(int step);
    void markUsed(EditorTab *editor);

    QList<QPointer<EditorTab>> m_recent;   // ordre d'utilisation (non propriétaire)
    QList<EditorTab *> m_cycle;            // liste figée pendant un parcours ctrl-tab
    int m_cyclePos = -1;                   // -1 : pas de parcours en cours
    EditorSettings m_settings;
    QList<QKeySequence> m_reservedKeys;
    const SnippetLibrary *m_library = nullptr;
    QList<QAction *> m_contextActions;   // non propriétaire : registre de commandes
    Theme m_theme = Theme::dark();
    QString m_defaultDir;
    bool m_autoSaved = false;
    std::function<QList<EditorTab *>()> m_allEditors;
    CloseAsker m_askClose;
    PathAsker m_askPath;
};
