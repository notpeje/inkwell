#pragma once

// Éditeurs ouverts d'un espace, répartis en une ou deux colonnes d'onglets (EditorTabs). Ce qui
// vaut pour tous les fichiers ouverts (recherche, linter, copies de secours, disque…) passe par
// ici ; ce qui vaut pour « le fichier courant » suit la colonne active, celle du dernier curseur.
//
// Un fichier n'est ouvert que dans une colonne. La seconde est créée au premier usage, puis
// cachée quand elle se vide : si c'est celle de gauche qui se vide, l'autre prend sa place.
// Le cahier et les agents n'ont qu'une colonne, la leur.

#include "config/EditorSettings.h"
#include "editor/TextEncoding.h"
#include "editor/Theme.h"

#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QPointer>

class EditorTab;
class EditorTabs;
class QAction;
class QSplitter;
class QWidget;
class SnippetLibrary;

class EditorColumns : public QObject
{
    Q_OBJECT

public:
    static constexpr int MinWidth = 160;   // px, chaque colonne d'un séparateur

    // Une seule colonne, créée ailleurs.
    explicit EditorColumns(EditorTabs *only, QObject *parent = nullptr);
    // Jusqu'à deux colonnes, créées dans ce séparateur.
    explicit EditorColumns(QSplitter *splitter, QObject *parent = nullptr);

    EditorTabs *left() const { return m_columns.first(); }
    EditorTabs *right() const;   // nullptr : une seule colonne
    EditorTabs *active() const { return m_active; }
    // Colonne d'un éditeur ; nullptr s'il n'est pas ouvert ici.
    EditorTabs *columnOf(const EditorTab *editor) const;
    bool isOnRight(const QString &path) const;

    // Ceux de gauche, puis ceux de droite.
    QList<EditorTab *> editors() const;
    // Onglet courant de chaque colonne, celui de la colonne active en premier.
    QList<EditorTab *> shownEditors() const;
    EditorTab *currentEditor() const;
    EditorTab *findEditor(const QString &path) const;
    // Colonne active d'abord, du plus récent au plus ancien.
    QList<EditorTab *> recentEditors() const;

    // Comme EditorTabs : dans la colonne où le fichier est ouvert, sinon dans l'active.
    EditorTab *openFile(const QString &path);
    EditorTab *openRecovered(const QString &path, const QString &text, TextEncoding::Id encoding);
    // Ouvre le fichier à droite, ou l'y déplace tel quel (texte, curseur, historique) ; déjà à
    // droite, il passe à gauche. Reste où il est si c'est le seul fichier ouvert.
    EditorTab *openBeside(const QString &path);
    // Met cet éditeur devant, sa colonne active.
    void show(EditorTab *editor);
    bool save(EditorTab *editor);
    bool close(EditorTab *editor);
    bool confirmCloseAll();

    // Donne le curseur à cette colonne ; sans effet s'il n'y en a qu'une.
    void focusLeft();
    void focusRight();

    // Réglages des deux colonnes, présentes et à venir.
    void applySettings(const EditorSettings &settings, const Theme &theme);
    void setReservedKeys(const QList<QKeySequence> &keys);
    void setSnippetLibrary(const SnippetLibrary *library);
    void setContextActions(const QList<QAction *> &actions);
    void setDefaultDir(const QString &dir);
    // Bouton à gauche des onglets de la colonne de gauche (EditorTabs::setLeadingWidget).
    void setLeadingWidget(QWidget *widget);

Q_SIGNALS:
    // Seconde colonne créée, encore vide et cachée.
    void columnAdded(EditorTabs *tabs);
    // Éditeur courant de la colonne active changé, ou son nom / son état modifié.
    void currentEditorChanged(EditorTab *editor);
    // Onglet courant d'une colonne quelconque changé, ou colonnes changées.
    void shownEditorsChanged();
    // Signaux des deux colonnes.
    void editorOpened(EditorTab *editor);
    void fileSaved(const QString &path);
    void errorOccurred(const QString &title, const QString &message);

private:
    void addColumn(EditorTabs *tabs);
    EditorTabs *ensureRight();
    void activate(EditorTabs *tabs);
    void focusColumn(EditorTabs *tabs);
    void onCurrentChanged(EditorTabs *tabs, EditorTab *editor);
    void onFocusChanged(const QWidget *old, const QWidget *now);
    void moveTo(EditorTab *editor, EditorTabs *target);
    // Colonne vide : cachée, l'autre prend toute la largeur.
    void collapse(EditorTabs *empty);
    void updateDimming();

    QSplitter *m_splitter = nullptr;   // non propriétaire ; nullptr : une seule colonne
    QList<EditorTabs *> m_columns;     // une ou deux, de gauche à droite ; la droite peut être cachée
    EditorTabs *m_active = nullptr;
    bool m_moving = false;             // onglet entre deux colonnes : signaux et focus retenus
    QPointer<QWidget> m_leading;
};
