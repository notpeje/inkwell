#pragma once

// La feuille : affichage, outils, sélection et gestes de la souris.

#include "draw/DrawRenderer.h"
#include "draw/DrawScene.h"

#include <QSet>
#include <QWidget>

class TextOverlay;

class DrawCanvas : public QWidget
{
    Q_OBJECT

public:
    enum class Tool { Select, Rectangle, Ellipse, Line, Arrow, Pencil, Text };

    explicit DrawCanvas(QWidget *parent = nullptr);

    DrawScene &scene() { return m_scene; }
    Tool tool() const { return m_tool; }
    void setTool(Tool tool);
    QSet<QString> selection() const { return m_selection; }
    void setSelection(const QSet<QString> &ids);
    bool isEditingText() const;

    // Style des prochains éléments, appliqué aussi à la sélection.
    const DrawElement &style() const { return m_style; }
    void setStroke(const QColor &color);
    void setFill(const QColor &color);   // invalide : sans fond
    void setFillStyle(const QString &name);
    void setStrokeWidth(double width);

    // Feuille sombre (couleurs éclaircies) ou claire, et sa couleur.
    void setPaper(bool dark, const QColor &paper);
    // Geste de la souris en cours : le dessin n'est pas dans un état à garder.
    bool isBusy() const { return m_gesture != Gesture::None; }

    double zoom() const { return m_zoom; }
    void setZoom(double zoom, QPointF screenAnchor);
    void resetZoom();
    void showAll();
    QPointF toScene(QPointF screen) const { return (screen - m_offset) / m_zoom; }
    QPointF toScreen(QPointF scene) const { return scene * m_zoom + m_offset; }

public Q_SLOTS:
    void undo();
    void redo();
    void deleteSelection();
    void duplicateSelection();
    void copySelection();
    void cutSelection();
    void paste();
    void selectAll();
    // Échap : annule le geste, termine le texte, ou revient à la sélection vide.
    void escape();
    // Valide la saisie en cours (avant d'enregistrer, de changer d'outil…).
    void finishText();

Q_SIGNALS:
    void toolChanged();
    void zoomChanged();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    enum class Gesture { None, Pan, Rubber, Move, Resize, Point, Create };

    QString elementAt(QPointF scenePoint) const;
    const DrawElement *boxAt(QPointF scenePoint) const;
    // Trait seul sélectionné : ses points se déplacent un à un.
    const DrawElement *singleLinear() const;
    QList<QPointF> handles() const;   // coordonnées de l'écran
    int handleAt(QPointF screen) const;
    void cancelGesture();
    void updateCursor(QPointF screen);
    void dropMissingSelection();

    void beginCreate(QPointF point);
    void updateCreate(QPointF point, bool constrained);
    void endCreate();
    void moveSelection(QPointF delta);
    void resizeSelection(QPointF point, bool constrained);
    void movePoint(QPointF point, bool constrained);
    template<typename Change> void changeSelection(Change change);

    void editTextAt(QPointF scenePoint);
    void editElementText(const DrawElement &text);
    void editBoxText(const DrawElement &box);

    DrawScene m_scene;
    DrawRenderer m_renderer;
    DrawElement m_style;
    Tool m_tool = Tool::Select;
    QSet<QString> m_selection;

    QPointF m_offset{0, 0};
    double m_zoom = 1;

    Gesture m_gesture = Gesture::None;
    DrawScene::Elements m_before;     // état au début du geste
    QPointF m_pressScreen, m_pressScene, m_lastScreen;
    int m_handle = -1;
    QString m_created;
    QList<QPointF> m_drawn;           // points bruts du trait libre
    QSet<QString> m_rubberBase;       // sélection conservée avec Maj

    TextOverlay *m_overlay;
    QString m_editedId;               // texte modifié, ou vide
    QString m_editedBox;              // forme dont on écrit le texte, ou vide
    QPointF m_newTextPoint;
};
