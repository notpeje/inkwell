#include "draw/DrawCanvas.h"

#include "draw/HandFont.h"
#include "draw/StrokeSmoother.h"
#include "draw/TextOverlay.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <numbers>

using Type = DrawElement::Type;

namespace {

constexpr double HandleSize = 8;
constexpr double GridStep = 20;
constexpr double MinZoom = 0.1, MaxZoom = 8;
const QColor Accent(0x3b, 0x7d, 0xdd);

QString clipboardType() { return QStringLiteral("application/vnd.excalidraw+json"); }

// Direction ramenée au multiple de 15° le plus proche.
QPointF snapAngle(QPointF from, QPointF to)
{
    const QPointF d = to - from;
    constexpr double step = std::numbers::pi / 12;
    const double angle = std::round(std::atan2(d.y(), d.x()) / step) * step;
    const double length = std::hypot(d.x(), d.y());
    return from + QPointF(std::cos(angle) * length, std::sin(angle) * length);
}

} // namespace

DrawCanvas::DrawCanvas(QWidget *parent) : QWidget(parent), m_overlay(new TextOverlay(this))
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setMinimumSize(200, 150);
    connect(&m_scene, &DrawScene::changed, this, qOverload<>(&QWidget::update));
    connect(m_overlay, &TextOverlay::finished, this, &DrawCanvas::finishText);
}

bool DrawCanvas::isEditingText() const
{
    return !m_overlay->isHidden();
}

void DrawCanvas::setTool(Tool tool)
{
    finishText();
    cancelGesture();
    m_tool = tool;
    if (tool != Tool::Select)
        m_selection.clear();
    updateCursor(mapFromGlobal(QCursor::pos()));
    update();
    Q_EMIT toolChanged();
}

void DrawCanvas::setSelection(const QSet<QString> &ids)
{
    m_selection = ids;
    update();
}

void DrawCanvas::setPaper(bool dark, const QColor &paper)
{
    m_renderer.setDark(dark);
    m_renderer.setPaper(paper);
    update();
}

// --- Style ---------------------------------------------------------------------

template<typename Change> void DrawCanvas::changeSelection(Change change)
{
    const auto before = m_scene.elements();
    auto elements = before;
    for (DrawElement &e : elements) {
        if (e.type != Type::Unknown && m_selection.contains(e.id))
            change(e);
    }
    m_scene.setElements(elements);
    m_scene.commit(before);
}

void DrawCanvas::setStroke(const QColor &color)
{
    finishText();
    m_style.stroke = color;
    changeSelection([&](DrawElement &e) { e.stroke = color; });
}

void DrawCanvas::setFill(const QColor &color)
{
    finishText();
    m_style.fill = color;
    changeSelection([&](DrawElement &e) {
        if (e.isBox())
            e.fill = color;
    });
}

void DrawCanvas::setFillStyle(const QString &name)
{
    finishText();
    m_style.fillStyle = name;
    changeSelection([&](DrawElement &e) { e.fillStyle = name; });
}

void DrawCanvas::setStrokeWidth(double width)
{
    finishText();
    m_style.strokeWidth = width;
    changeSelection([&](DrawElement &e) { e.strokeWidth = width; });
}

// --- Vue -----------------------------------------------------------------------

void DrawCanvas::setZoom(double zoom, QPointF screenAnchor)
{
    finishText();
    const QPointF fixed = toScene(screenAnchor);
    m_zoom = std::clamp(zoom, MinZoom, MaxZoom);
    m_offset = screenAnchor - fixed * m_zoom;
    update();
    Q_EMIT zoomChanged();
}

void DrawCanvas::resetZoom()
{
    setZoom(1, QRectF(rect()).center());
}

void DrawCanvas::showAll()
{
    finishText();
    const QRectF all = m_scene.bounds();
    constexpr double margin = 40;
    m_zoom = std::clamp(std::min((width() - 2 * margin) / std::max(all.width(), 1.0),
                                 (height() - 2 * margin) / std::max(all.height(), 1.0)), MinZoom, 1.0);
    m_offset = QRectF(rect()).center() - all.center() * m_zoom;
    update();
    Q_EMIT zoomChanged();
}

void DrawCanvas::wheelEvent(QWheelEvent *event)
{
    if (m_gesture == Gesture::None)
        setZoom(m_zoom * std::pow(1.0015, event->angleDelta().y()), event->position());
    event->accept();
}

// --- Affichage -----------------------------------------------------------------

void DrawCanvas::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), m_renderer.paper());
    const QRectF visible(toScene({0, 0}), toScene(QPointF(width(), height())));

    if (m_zoom >= 0.5) {   // quadrillage de cahier, très pâle
        QColor grid = Accent;
        grid.setAlpha(28);
        painter.setPen(grid);
        for (double x = std::ceil(visible.left() / GridStep) * GridStep; x < visible.right(); x += GridStep)
            painter.drawLine(QPointF(toScreen({x, 0}).x(), 0), QPointF(toScreen({x, 0}).x(), height()));
        for (double y = std::ceil(visible.top() / GridStep) * GridStep; y < visible.bottom(); y += GridStep)
            painter.drawLine(QPointF(0, toScreen({0, y}).y()), QPointF(width(), toScreen({0, y}).y()));
    }

    painter.setRenderHint(QPainter::Antialiasing);
    painter.save();
    painter.translate(m_offset);
    painter.scale(m_zoom, m_zoom);
    QString hidden;
    if (isEditingText()) {
        const DrawElement *label = m_scene.boundText(m_editedBox);
        hidden = label ? label->id : m_editedId;
    }
    m_renderer.paint(painter, m_scene.elements(), visible, hidden);
    painter.restore();

    if (m_gesture == Gesture::Rubber) {
        QColor tint = Accent;
        tint.setAlpha(30);
        painter.setPen(Accent);
        painter.setBrush(tint);
        painter.drawRect(QRectF(m_pressScreen, m_lastScreen).normalized());
    }
    if (m_selection.isEmpty() || m_gesture == Gesture::Create || isEditingText())
        return;
    painter.setPen(QPen(Accent, 1));
    painter.setBrush(Qt::NoBrush);
    if (!singleLinear()) {
        const QRectF box = m_scene.boundsOf(m_selection);
        painter.drawRect(QRectF(toScreen(box.topLeft()), toScreen(box.bottomRight())).adjusted(-4, -4, 4, 4));
    }
    painter.setBrush(m_renderer.paper());
    for (const QPointF &h : handles())
        painter.drawRoundedRect(QRectF(h.x() - HandleSize / 2, h.y() - HandleSize / 2, HandleSize, HandleSize), 2, 2);
}

// --- Sélection -----------------------------------------------------------------

QString DrawCanvas::elementAt(QPointF point) const
{
    const auto &elements = m_scene.elements();
    for (auto it = elements.crbegin(); it != elements.crend(); ++it) {
        if (DrawRenderer::hit(*it, point, 6 / m_zoom))
            return m_scene.find(it->containerId) ? it->containerId : it->id;
    }
    return {};
}

const DrawElement *DrawCanvas::boxAt(QPointF point) const
{
    const auto &elements = m_scene.elements();
    for (auto it = elements.crbegin(); it != elements.crend(); ++it) {
        if (it->isBox() && it->bounds().contains(point))
            return &*it;
    }
    return nullptr;
}

const DrawElement *DrawCanvas::singleLinear() const
{
    if (m_selection.size() != 1)
        return nullptr;
    const DrawElement *e = m_scene.find(*m_selection.begin());
    return e && e->isLinear() && e->angle == 0 ? e : nullptr;
}

QList<QPointF> DrawCanvas::handles() const
{
    QList<QPointF> result;
    if (m_selection.isEmpty())
        return result;
    if (const DrawElement *line = singleLinear()) {
        for (const QPointF &p : line->scenePoints())
            result << toScreen(p);
        return result;
    }
    const QRectF box = m_scene.boundsOf(m_selection);
    const QRectF screen = QRectF(toScreen(box.topLeft()), toScreen(box.bottomRight())).adjusted(-4, -4, 4, 4);
    return {screen.topLeft(), screen.topRight(), screen.bottomRight(), screen.bottomLeft()};
}

int DrawCanvas::handleAt(QPointF screen) const
{
    const QList<QPointF> all = handles();
    for (int i = 0; i < all.size(); ++i) {
        const QPointF d = all[i] - screen;
        if (std::max(std::abs(d.x()), std::abs(d.y())) <= HandleSize)
            return i;
    }
    return -1;
}

void DrawCanvas::dropMissingSelection()
{
    m_selection.removeIf([&](const QString &id) { return !m_scene.find(id); });
}

void DrawCanvas::updateCursor(QPointF screen)
{
    Qt::CursorShape shape = Qt::ArrowCursor;
    if (m_gesture == Gesture::Pan) {
        shape = Qt::ClosedHandCursor;
    } else if (m_tool == Tool::Text) {
        shape = Qt::IBeamCursor;
    } else if (m_tool != Tool::Select) {
        shape = Qt::CrossCursor;
    } else if (const int h = handleAt(screen); h >= 0) {
        shape = singleLinear() ? Qt::PointingHandCursor : h % 2 == 0 ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor;
    } else if (!elementAt(toScene(screen)).isEmpty()) {
        shape = Qt::SizeAllCursor;
    }
    setCursor(shape);
}

void DrawCanvas::cancelGesture()
{
    if (m_gesture != Gesture::None && m_gesture != Gesture::Pan && m_gesture != Gesture::Rubber)
        m_scene.setElements(m_before);
    m_gesture = Gesture::None;
    dropMissingSelection();
    update();
}

// --- Souris --------------------------------------------------------------------

void DrawCanvas::mousePressEvent(QMouseEvent *event)
{
    if (m_gesture != Gesture::None)
        return;
    finishText();
    setFocus();
    m_pressScreen = m_lastScreen = event->position();
    m_pressScene = toScene(m_pressScreen);
    if (event->button() == Qt::MiddleButton) {
        m_gesture = Gesture::Pan;
        updateCursor(m_pressScreen);
        return;
    }
    if (event->button() != Qt::LeftButton)
        return;
    m_before = m_scene.elements();
    if (m_tool == Tool::Text) {
        editTextAt(m_pressScene);
        return;
    }
    if (m_tool != Tool::Select) {
        beginCreate(m_pressScene);
        return;
    }

    m_handle = handleAt(m_pressScreen);
    if (m_handle >= 0) {
        m_gesture = singleLinear() ? Gesture::Point : Gesture::Resize;
        return;
    }
    const bool extend = event->modifiers() & Qt::ShiftModifier;
    const QString id = elementAt(m_pressScene);
    if (!id.isEmpty()) {
        if (extend && m_selection.contains(id))
            m_selection.remove(id);
        else if (extend)
            m_selection.insert(id);
        else if (!m_selection.contains(id))
            m_selection = {id};
        m_gesture = Gesture::Move;
    } else if (!extend && !m_selection.isEmpty() && !singleLinear()
               && m_scene.boundsOf(m_selection).contains(m_pressScene)) {
        m_gesture = Gesture::Move;   // à l'intérieur du cadre de sélection
    } else {
        if (!extend)
            m_selection.clear();
        m_rubberBase = m_selection;
        m_gesture = Gesture::Rubber;
    }
    update();
}

void DrawCanvas::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF screen = event->position();
    const QPointF point = toScene(screen);
    const bool constrained = event->modifiers() & Qt::ShiftModifier;
    switch (m_gesture) {
    case Gesture::None:
        updateCursor(screen);
        break;
    case Gesture::Pan:
        m_offset += screen - m_lastScreen;
        update();
        break;
    case Gesture::Rubber: {
        const QRectF zone = QRectF(m_pressScene, point).normalized();
        m_selection = m_rubberBase;
        for (const DrawElement &e : m_scene.elements()) {
            if (e.type != Type::Unknown && e.containerId.isEmpty() && zone.contains(e.bounds()))
                m_selection << e.id;
        }
        update();
        break;
    }
    case Gesture::Move:
        // Un clic qui tremble un peu ne déplace rien.
        if (m_scene.elements() != m_before || (screen - m_pressScreen).manhattanLength() > 3)
            moveSelection(point - m_pressScene);
        break;
    case Gesture::Resize:
        resizeSelection(point, constrained);
        break;
    case Gesture::Point:
        movePoint(point, constrained);
        break;
    case Gesture::Create:
        updateCreate(point, constrained);
        break;
    }
    m_lastScreen = screen;
}

void DrawCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    const bool ends = m_gesture == Gesture::Pan ? event->button() == Qt::MiddleButton
                                                : event->button() == Qt::LeftButton;
    if (m_gesture == Gesture::None || !ends)
        return;
    const Gesture done = m_gesture;
    m_gesture = Gesture::None;
    if (done == Gesture::Create)
        endCreate();
    else if (done != Gesture::Pan && done != Gesture::Rubber)
        m_scene.commit(m_before);
    updateCursor(event->position());
    update();
}

void DrawCanvas::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || m_tool != Tool::Select) {
        mousePressEvent(event);
        return;
    }
    cancelGesture();
    editTextAt(toScene(event->position()));
}

void DrawCanvas::moveSelection(QPointF delta)
{
    auto elements = m_before;
    const QSet<QString> moved = m_scene.withBoundTexts(m_selection);
    for (DrawElement &e : elements) {
        if (moved.contains(e.id))
            e.rect.translate(delta);
    }
    m_scene.setElements(elements);
}

void DrawCanvas::resizeSelection(QPointF point, bool constrained)
{
    m_scene.setElements(m_before);
    const QRectF from = m_scene.boundsOf(m_selection);
    const QPointF corners[] = {from.topLeft(), from.topRight(), from.bottomRight(), from.bottomLeft()};
    const QPointF grabbed = corners[m_handle], fixed = corners[(m_handle + 2) % 4];
    // Le coin suit la souris sans sauter : la poignée est un peu en dehors du cadre.
    QPointF corner = grabbed + point - m_pressScene;

    const DrawElement *only = m_selection.size() == 1 ? m_scene.find(*m_selection.begin()) : nullptr;
    const QPointF size = grabbed - fixed;
    if ((constrained || (only && only->type == Type::Text)) && size.x() != 0 && size.y() != 0) {
        const QPointF wanted = corner - fixed;
        const double scale = std::max({wanted.x() / size.x(), wanted.y() / size.y(), 0.05});
        corner = fixed + size * scale;
    }
    // to : cadre d'arrivée, orienté comme from (taille négative si on passe de l'autre côté).
    const auto edge = [&](double a, double g, double moved) { return a == g ? moved : a; };
    QRectF to;
    to.setCoords(edge(from.left(), grabbed.x(), corner.x()), edge(from.top(), grabbed.y(), corner.y()),
                 from.width() > 0 ? edge(from.right(), grabbed.x(), corner.x()) : from.right(),
                 from.height() > 0 ? edge(from.bottom(), grabbed.y(), corner.y()) : from.bottom());

    auto elements = m_before;
    for (DrawElement &e : elements) {
        if (e.type != Type::Unknown && m_selection.contains(e.id))
            e.mapRect(from, to);
    }
    m_scene.setElements(elements);
    m_scene.layoutBoundTexts();
}

void DrawCanvas::movePoint(QPointF point, bool constrained)
{
    m_scene.setElements(m_before);
    const DrawElement *line = singleLinear();
    if (!line)
        return;
    QList<QPointF> points = line->scenePoints();
    if (m_handle >= points.size())
        return;
    if (constrained && points.size() > 1)
        point = snapAngle(points[m_handle == 0 ? 1 : m_handle - 1], point);
    points[m_handle] = point;
    DrawElement changed = *line;
    changed.setScenePoints(points);
    m_scene.update(changed);
}

// --- Création ------------------------------------------------------------------

void DrawCanvas::beginCreate(QPointF point)
{
    static const QHash<Tool, Type> types{{Tool::Rectangle, Type::Rectangle}, {Tool::Ellipse, Type::Ellipse},
                                         {Tool::Line, Type::Line}, {Tool::Arrow, Type::Arrow},
                                         {Tool::Pencil, Type::Freedraw}};
    DrawElement e = DrawElement::create(types.value(m_tool));
    e.stroke = m_style.stroke;
    e.strokeWidth = m_style.strokeWidth;
    if (e.isBox()) {
        e.fill = m_style.fill;
        e.fillStyle = m_style.fillStyle;
    }
    if (e.hasPoints())
        e.setScenePoints({point});
    else
        e.rect = QRectF(point, QSizeF(0, 0));
    m_drawn = {point};
    m_created = e.id;
    m_selection.clear();
    m_gesture = Gesture::Create;
    m_scene.append(e);
}

void DrawCanvas::updateCreate(QPointF point, bool constrained)
{
    const DrawElement *current = m_scene.find(m_created);
    if (!current)
        return;
    DrawElement e = *current;
    if (e.type == Type::Freedraw) {
        m_drawn << point;
        e.setScenePoints(StrokeSmoother::smooth(m_drawn, 2.5 / m_zoom));
    } else if (e.isLinear()) {
        e.setScenePoints({m_pressScene, constrained ? snapAngle(m_pressScene, point) : point});
    } else {
        QPointF d = point - m_pressScene;
        if (constrained) {
            const double side = std::max(std::abs(d.x()), std::abs(d.y()));
            d = {std::copysign(side, d.x()), std::copysign(side, d.y())};
        }
        e.rect = QRectF(m_pressScene, m_pressScene + d).normalized();
    }
    m_scene.update(e);
}

void DrawCanvas::endCreate()
{
    const DrawElement *e = m_scene.find(m_created);
    if (!e)
        return;
    const bool pencil = e->type == Type::Freedraw;
    const QSizeF size = e->bounds().size() * m_zoom;
    // Simple clic : rien à créer (sauf un point au crayon).
    if (!pencil && std::max(size.width(), size.height()) < 4) {
        m_scene.setElements(m_before);
        return;
    }
    m_scene.commit(m_before);
    if (!pencil) {   // le crayon reste en main
        setTool(Tool::Select);
        setSelection({m_created});
    }
}

// --- Texte ---------------------------------------------------------------------

void DrawCanvas::editTextAt(QPointF point)
{
    const DrawElement *target = m_scene.find(elementAt(point));
    if (target && target->type == Type::Text) {
        editElementText(*target);
        return;
    }
    if (const DrawElement *box = target && target->isBox() ? target : boxAt(point)) {
        editBoxText(*box);
        return;
    }
    m_editedId.clear();
    m_editedBox.clear();
    // Le clic tombe au milieu de la première ligne.
    m_newTextPoint = point - QPointF(0, m_style.fontSize * HandFont::LineHeight / 2);
    m_selection.clear();
    m_overlay->start({}, toScreen(m_newTextPoint), m_style.fontSize * m_zoom,
                     m_renderer.displayColor(m_style.stroke), false);
    update();
}

void DrawCanvas::editElementText(const DrawElement &text)
{
    m_editedId = text.id;
    m_editedBox.clear();
    m_selection = {text.id};
    m_overlay->start(text.text, toScreen(text.rect.topLeft()), text.fontSize * m_zoom,
                     m_renderer.displayColor(text.stroke), false);
    update();
}

void DrawCanvas::editBoxText(const DrawElement &box)
{
    const DrawElement *label = m_scene.boundText(box.id);
    m_editedId.clear();
    m_editedBox = box.id;
    m_selection = {box.id};
    const DrawElement &look = label ? *label : m_style;
    m_overlay->start(label ? label->text : QString(), toScreen(box.rect.center()), look.fontSize * m_zoom,
                     m_renderer.displayColor(look.stroke), true);
    update();
}

void DrawCanvas::finishText()
{
    if (!isEditingText())
        return;
    const QString text = m_overlay->toPlainText();
    {
        // Cacher la saisie lui retire le focus, ce qui rappellerait finishText.
        const QSignalBlocker blocker(m_overlay);
        m_overlay->hide();
    }
    const auto before = m_scene.elements();
    if (!m_editedBox.isEmpty()) {
        m_scene.setBoundText(m_editedBox, text, m_style);
    } else if (text.trimmed().isEmpty()) {
        if (!m_editedId.isEmpty())
            m_scene.remove({m_editedId});
    } else if (const DrawElement *current = m_scene.find(m_editedId)) {
        DrawElement e = *current;
        if (e.text != text) {
            e.text = text;
            e.fitText();
            m_scene.update(e);
        }
    } else {
        DrawElement e = DrawElement::create(Type::Text);
        e.stroke = m_style.stroke;
        e.fontSize = m_style.fontSize;
        e.text = text;
        e.rect.moveTopLeft(m_newTextPoint);
        e.fitText();
        m_scene.append(e);
        m_selection = {e.id};
    }
    m_scene.commit(before);
    dropMissingSelection();
    setFocus();
    if (m_tool == Tool::Text)
        m_tool = Tool::Select;
    Q_EMIT toolChanged();
    update();
}

// --- Commandes -----------------------------------------------------------------

void DrawCanvas::undo()
{
    finishText();
    cancelGesture();
    m_scene.undo();
    dropMissingSelection();
}

void DrawCanvas::redo()
{
    finishText();
    cancelGesture();
    m_scene.redo();
    dropMissingSelection();
}

void DrawCanvas::deleteSelection()
{
    if (m_selection.isEmpty())
        return;
    const auto before = m_scene.elements();
    m_scene.remove(m_selection);
    m_scene.commit(before);
    m_selection.clear();
    update();
}

void DrawCanvas::copySelection()
{
    if (m_selection.isEmpty())
        return;
    const QSet<QString> ids = m_scene.withBoundTexts(m_selection);
    QJsonArray elements;
    for (const DrawElement &e : m_scene.elements()) {
        if (ids.contains(e.id))
            elements << e.toJson();
    }
    const QByteArray json = QJsonDocument(QJsonObject{
        {QStringLiteral("type"), QStringLiteral("excalidraw/clipboard")},
        {QStringLiteral("elements"), elements}}).toJson();
    auto *data = new QMimeData;   // le presse-papiers en prend possession
    data->setData(clipboardType(), json);
    data->setText(QString::fromUtf8(json));   // lu par Excalidraw dans le navigateur
    QGuiApplication::clipboard()->setMimeData(data);
}

void DrawCanvas::cutSelection()
{
    copySelection();
    deleteSelection();
}

void DrawCanvas::paste()
{
    const QString text = QGuiApplication::clipboard()->text();
    const QJsonObject root = QJsonDocument::fromJson(text.toUtf8()).object();
    const auto before = m_scene.elements();
    DrawScene::Elements elements;
    if (root[QLatin1StringView("type")].toString().startsWith(QLatin1StringView("excalidraw"))) {
        for (const QJsonValue &value : root[QLatin1StringView("elements")].toArray())
            elements << DrawElement::fromJson(value.toObject());
        elements.removeIf([](const DrawElement &e) { return e.type == Type::Unknown; });
        setSelection(m_scene.insertCopies(elements, {GridStep, GridStep}));
    } else if (!text.trimmed().isEmpty()) {
        DrawElement e = DrawElement::create(Type::Text);
        e.stroke = m_style.stroke;
        e.text = text;
        e.fitText();
        e.rect.moveCenter(toScene(QRectF(rect()).center()));
        m_scene.append(e);
        setSelection({e.id});
    }
    m_scene.commit(before);
}

void DrawCanvas::duplicateSelection()
{
    if (m_selection.isEmpty())
        return;
    const QSet<QString> ids = m_scene.withBoundTexts(m_selection);
    const auto before = m_scene.elements();
    auto copies = before;
    copies.removeIf([&](const DrawElement &e) { return e.type == Type::Unknown || !ids.contains(e.id); });
    QSet<QString> created = m_scene.insertCopies(copies, {GridStep, GridStep});
    created.removeIf([&](const QString &id) { return !m_scene.find(id)->containerId.isEmpty(); });
    m_scene.commit(before);
    setSelection(created);
}

void DrawCanvas::selectAll()
{
    finishText();
    setTool(Tool::Select);
    for (const DrawElement &e : m_scene.elements()) {
        if (e.type != Type::Unknown && e.containerId.isEmpty())
            m_selection << e.id;
    }
    update();
}

void DrawCanvas::escape()
{
    if (m_gesture != Gesture::None) {
        cancelGesture();
    } else if (isEditingText()) {
        finishText();
    } else {
        m_selection.clear();
        setTool(Tool::Select);
    }
}

void DrawCanvas::keyPressEvent(QKeyEvent *event)
{
    const double step = event->modifiers() & Qt::ShiftModifier ? GridStep : 1;
    QPointF delta;
    switch (event->key()) {
    case Qt::Key_Escape:
        escape();
        return;
    case Qt::Key_Left: delta = {-step, 0}; break;
    case Qt::Key_Right: delta = {step, 0}; break;
    case Qt::Key_Up: delta = {0, -step}; break;
    case Qt::Key_Down: delta = {0, step}; break;
    default:
        QWidget::keyPressEvent(event);
        return;
    }
    if (m_gesture == Gesture::None && !m_selection.isEmpty()) {
        m_before = m_scene.elements();
        moveSelection(delta);
        m_scene.commit(m_before);
    }
}
