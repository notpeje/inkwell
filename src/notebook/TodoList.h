#pragma once

// Liste de tâches d'un fichier .todo du cahier (JSON), sans widgets.
//
// Les tâches à faire viennent d'abord, dans l'ordre choisi ; les tâches faites suivent, dans
// l'ordre où elles l'ont été. Champs inconnus (racine et tâches) gardés tels quels.
// Annulation par instantanés du JSON ; relire le fichier (fromJson) l'efface.

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QStringList>

class TodoList : public QObject
{
    Q_OBJECT

public:
    static constexpr int UndoLimit = 200;
    static constexpr int TagLength = 6;   // caractères au plus d'un tag

    explicit TodoList(QObject *parent = nullptr);

    // Texte vide : liste neuve. Faux (liste inchangée, error rempli) si illisible.
    bool fromJson(const QByteArray &json, QString *error = nullptr);
    QByteArray toJson() const;

    int count() const { return int(m_tasks.size()); }
    int pendingCount() const;   // tâches à faire, en tête
    QString id(int index) const;
    QString text(int index) const;
    QString tag(int index) const;   // vide : sans tag
    bool isDone(int index) const;
    // Jours de création et de fin (sans l'heure) ; invalides si absents ou illisibles. Les dates
    // écrites avec l'heure (premières versions) se lisent aussi.
    QDate created(int index) const;
    QDate doneAt(int index) const;
    int indexOf(const QString &id) const;   // -1 si absente
    // Recherche dans le texte seul : chaque mot de query s'y trouve, sans casse ni accents.
    static bool matches(const QString &text, const QString &query);
    // Tag tel qu'il est gardé : sans espaces, TagLength caractères au plus.
    static QString cleanTag(const QString &tag);

    // Changements : chacun annulable. Index hors limites ou rien à changer : sans effet.
    // Ajoute à la fin des tâches à faire ; rend l'identifiant (vide si texte vide).
    QString add(const QString &text, const QString &tag = {});
    QStringList addLines(const QString &text);   // une tâche par ligne non vide
    void setText(int index, const QString &text);
    void setTag(int index, const QString &tag);   // vide : retire le tag
    // Texte et tag d'un coup, une seule annulation ; texte vide : l'ancien est gardé.
    void update(int index, const QString &text, const QString &tag);
    // Faite : passe en fin de liste ; à refaire : en fin des tâches à faire.
    void setDone(int index, bool done);
    void remove(const QStringList &ids);
    void removeDone();
    // Déplace parmi les tâches de même état (à faire, ou faites).
    void move(int from, int to);
    // Nouvel ordre des tâches à faire (identifiants) ; les inconnues gardent leur place relative.
    void reorderPending(const QStringList &ids);

    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    void undo();
    void redo();

Q_SIGNALS:
    void changed();

private:
    void record();       // avant un changement
    void restore(const QByteArray &json);
    QJsonObject newTask(const QString &text, const QString &tag = {}) const;

    QJsonObject m_root;          // sans « tasks »
    QList<QJsonObject> m_tasks;
    QList<QByteArray> m_undo, m_redo;
};
