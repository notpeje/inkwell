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
#include <QSet>
#include <QStringList>

class TodoList : public QObject
{
    Q_OBJECT

public:
    static constexpr int UndoLimit = 200;
    static constexpr int TagLength = 6;   // caractères au plus d'un tag

    // Filtres de la page, cumulés : texte (TodoList::matches), un tag, une période.
    struct Filter
    {
        QString text;
        bool byTag = false;   // vrai : seulement les tâches de tag (vide : sans tag)
        QString tag;
        QDate from, to;       // bornes comprises ; invalide : pas de borne
        bool isActive() const { return !text.trimmed().isEmpty() || byTag || from.isValid() || to.isValid(); }
    };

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
    // Vie de la tâche (création → fin, ou → today si elle n'est pas faite) et période [from, to]
    // se croisent. Bornes et dates invalides : pas de limite de ce côté.
    static bool overlaps(const QDate &created, const QDate &doneAt, const QDate &from, const QDate &to,
                         const QDate &today);
    bool accepts(int index, const Filter &filter, const QDate &today = QDate::currentDate()) const;
    // Tags présents, sans doublons (casse ignorée), dans l'ordre alphabétique.
    QStringList tags() const;
    bool hasUntagged() const;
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
    struct State   // partagé avec la liste : une étape d'annulation ne copie pas les tâches
    {
        QJsonObject root;
        QList<QJsonObject> tasks;
    };
    void restore(const State &state);
    QSet<QString> ids() const;
    // Identifiant hors de taken.
    static QJsonObject newTask(const QString &text, const QString &tag, const QSet<QString> &taken);

    QJsonObject m_root;          // sans « tasks »
    QList<QJsonObject> m_tasks;
    QList<State> m_undo, m_redo;
};
