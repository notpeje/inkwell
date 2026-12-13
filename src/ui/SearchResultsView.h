#pragma once

// Page de résultats, à droite des éditeurs (comme les résultats de project-find dans
// Pulsar) : en-tête (motif, nombre d'occurrences, « Tout remplacer », fermer), puis les
// occurrences groupées par fichier. Avec un texte de remplacement, chaque ligne montre
// l'aperçu : ancien texte barré, nouveau en vert. Un clic mène à l'occurrence.
//
// La page ne cherche ni ne remplace : SearchController la remplit et agit.

#include "editor/Theme.h"
#include "project/SearchHits.h"

#include <QWidget>

class QLabel;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;
class SearchResultDelegate;

class SearchResultsView : public QWidget
{
    Q_OBJECT

public:
    explicit SearchResultsView(QWidget *parent = nullptr);

    void setTheme(const Theme &theme);

    // Nouvelle recherche : page vidée, titre (« « foo » dans src »).
    void begin(const QString &title);
    // Ajoute un fichier (recherche en cours) ; setFiles remplace tout.
    void addFile(const FileHits &file);
    void setFiles(const QList<FileHits> &files);
    // Résumé de l'en-tête (« 12 occurrences dans 3 fichiers »).
    void setSummary(const QString &summary);
    // Aperçu des remplacements : actif si enabled ; regex : $1, $&… développés.
    void setReplacement(const QString &replacement, bool regex, bool enabled);

    const QList<FileHits> &files() const { return m_files; }
    int hitCount() const;
    QString title() const;
    QString summary() const;
    bool previewEnabled() const { return m_preview; }
    // Texte nouveau d'une occurrence (vide sans aperçu).
    QString replacementFor(const SearchHit &hit) const;
    // Ligne telle qu'affichée, pour les tests : « avant[ancien→nouveau]après » ou
    // « avant[ancien]après » sans aperçu.
    QString displayedText(int file, int hit) const;
    QTreeWidget *tree() const { return m_tree; }

    // Nombre de caractères gardés avant l'occurrence sur une longue ligne.
    static constexpr int ContextBefore = 40;
    static constexpr int ContextAfter = 160;

Q_SIGNALS:
    void hitActivated(int file, int hit);
    void replaceAllRequested();
    void closeRequested();

private:
    QTreeWidgetItem *makeFileItem(const FileHits &file, int fileIndex);
    void fillHitItem(QTreeWidgetItem *item, const SearchHit &hit) const;
    QString shownReplacement(const SearchHit &hit) const;
    void onItemActivated(QTreeWidgetItem *item);

    QList<FileHits> m_files;
    QString m_replacement;
    bool m_regex = false;
    bool m_preview = false;

    QLabel *m_title;   // enfants Qt de la page
    QLabel *m_summary;
    QPushButton *m_replaceAll;
    QTreeWidget *m_tree;
    SearchResultDelegate *m_delegate;
};
