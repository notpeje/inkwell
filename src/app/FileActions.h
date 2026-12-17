#pragma once

// Fichiers du projet créés, renommés ou mis à la corbeille depuis l'arborescence. Les onglets
// ouverts suivent un fichier ou un dossier renommé. Rien n'est jamais écrasé ni effacé
// définitivement : sans corbeille disponible, l'opération échoue.
//
// Les dialogues passent par des fonctions remplaçables, pour les tests.

#include <QObject>
#include <QString>

#include <functional>

class EditorTabs;

class FileActions : public QObject
{
    Q_OBJECT

public:
    // Titre, nom proposé → nom choisi ; vide : annulé.
    using NameAsker = std::function<QString(const QString &title, const QString &initial)>;
    using Confirmer = std::function<bool(const QString &question)>;

    // window : parent des dialogues.
    FileActions(EditorTabs *tabs, QWidget *window);

    void setNameAsker(NameAsker asker) { m_askName = std::move(asker); }
    void setConfirmer(Confirmer confirmer) { m_confirm = std::move(confirmer); }

    // Extension ajoutée à un nouveau fichier nommé sans (« .md » dans le cahier).
    void setDefaultSuffix(const QString &suffix) { m_defaultSuffix = suffix; }
    void newFile(const QString &dir);
    // Dessin du cahier : l'extension suffix est toujours ajoutée si elle manque.
    void newDrawing(const QString &dir, const QString &suffix);
    void newFolder(const QString &dir);
    void rename(const QString &path);
    void trash(const QString &path);

    // Message si name ne peut pas nommer un élément de dir (vide, « / », déjà pris…).
    static QString nameError(const QString &dir, const QString &name);

Q_SIGNALS:
    // Fichier ou dossier créé, ou nouveau chemin après un renommage.
    void created(const QString &path, bool isDir);
    void renamed(const QString &from, const QString &to);
    // Le contenu du projet a changé.
    void changed();
    void errorOccurred(const QString &title, const QString &message);

private:
    void createFile(const QString &title, const QString &path);
    // Chemin choisi dans dir ; vide si annulé ou refusé (erreur signalée).
    QString askPath(const QString &title, const QString &dir, const QString &initial, const QString &suffix = {});

    EditorTabs *m_tabs;
    NameAsker m_askName;
    QString m_defaultSuffix;
    Confirmer m_confirm;
};
