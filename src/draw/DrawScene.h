#pragma once

// Contenu d'un dessin : éléments dans l'ordre d'empilement, annulation, fichier .excalidraw.

#include "draw/DrawElement.h"

#include <QObject>
#include <QSet>

class DrawScene : public QObject
{
    Q_OBJECT

public:
    using Elements = QList<DrawElement>;

    explicit DrawScene(QObject *parent = nullptr) : QObject(parent) {}

    const Elements &elements() const { return m_elements; }
    const DrawElement *find(const QString &id) const;
    DrawElement *find(const QString &id);
    // Texte écrit dans la forme, ou nullptr.
    const DrawElement *boundText(const QString &containerId) const;
    // Les éléments choisis et les textes de leurs formes.
    QSet<QString> withBoundTexts(const QSet<QString> &ids) const;
    QRectF boundsOf(const QSet<QString> &ids) const;
    QRectF bounds() const;

    // Modifications en cours de geste : sans trace dans l'annulation.
    void setElements(const Elements &elements);
    void update(const DrawElement &element);
    void append(const DrawElement &element);
    void remove(const QSet<QString> &ids);
    // Ajoute des copies décalées, avec de nouveaux identifiants ; rend ceux des copies.
    QSet<QString> insertCopies(const Elements &originals, QPointF offset);
    // Écrit text dans la forme (vide : retire le texte) ; agrandit la forme s'il déborde.
    void setBoundText(const QString &containerId, const QString &text, const DrawElement &style);
    // Recentre les textes dans leur forme.
    void layoutBoundTexts();

    // Fin de geste : une étape d'annulation qui revient à before. Sans effet si rien n'a changé.
    void commit(const Elements &before);
    void undo();
    void redo();
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }

    bool isModified() const { return m_elements != m_saved; }
    void clear();
    // false et error rempli en cas d'échec ; le dessin courant est alors intact.
    bool load(const QString &path, QString *error);
    bool save(const QString &path, QString *error);
    bool fromJson(const QByteArray &data, QString *error);
    QByteArray toJson() const;

Q_SIGNALS:
    void changed();

private:
    void reset(const Elements &elements, const QJsonObject &root);

    Elements m_elements;
    Elements m_saved;
    QList<Elements> m_undo;
    QList<Elements> m_redo;
    QJsonObject m_root;   // reste du fichier : appState, images…
};
