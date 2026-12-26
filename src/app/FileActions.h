#pragma once

// Fichiers du projet créés, renommés ou mis à la corbeille depuis l'arborescence. Les onglets
// ouverts suivent un fichier ou un dossier renommé. Rien n'est jamais écrasé ni effacé
// définitivement : sans corbeille disponible, l'opération échoue.
//
// Les dialogues passent par des fonctions remplaçables, pour les tests.

#include <QObject>
#include <QString>

#include <functional>

class EditorColumns;

class FileActions : public QObject
{
    Q_OBJECT

public:
    // Titre, nom proposé → nom choisi ; vide : annulé.
    using NameAsker = std::function<QString(const QString &title, const QString &initial)>;
    using Confirmer = std::function<bool(const QString &question)>;

    // window : parent des dialogues.
    FileActions(EditorColumns *columns, QWidget *window);

    void setNameAsker(NameAsker asker) { m_askName = std::move(asker); }
    void setConfirmer(Confirmer confirmer) { m_confirm = std::move(confirmer); }

    void newFile(const QString &dir);
    // Dessin du cahier : l'extension suffix est toujours ajoutée si elle manque. Chemin créé, ou vide.
    QString newDrawing(const QString &dir, const QString &suffix);
    // Crée dir/name avec ce contenu, sans rien demander ; faux (erreur signalée) si impossible.
    bool create(const QString &title, const QString &dir, const QString &name, const QByteArray &content);
    void newFolder(const QString &dir);
    void rename(const QString &path);
    // Idem, extension remise si elle n'est pas tapée.
    void renameKeeping(const QString &path, const QString &suffix);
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
    bool createFile(const QString &title, const QString &path, const QByteArray &content = {});
    // Chemin choisi dans dir ; vide si annulé ou refusé (erreur signalée).
    QString askPath(const QString &title, const QString &dir, const QString &initial, const QString &suffix = {});

    EditorColumns *m_columns;
    NameAsker m_askName;
    Confirmer m_confirm;
};
