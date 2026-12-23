#include "draw/DrawScene.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>
#include <numbers>

namespace {
constexpr int MaxUndo = 200;
constexpr double TextPadding = 10;
}

const DrawElement *DrawScene::find(const QString &id) const
{
    const auto it = std::find_if(m_elements.cbegin(), m_elements.cend(),
                                 [&](const DrawElement &e) { return e.id == id; });
    return it == m_elements.cend() ? nullptr : &*it;
}

DrawElement *DrawScene::find(const QString &id)
{
    const auto it = std::find_if(m_elements.begin(), m_elements.end(),
                                 [&](const DrawElement &e) { return e.id == id; });
    return it == m_elements.end() ? nullptr : &*it;
}

const DrawElement *DrawScene::boundText(const QString &containerId) const
{
    for (const DrawElement &e : m_elements) {
        if (e.type == DrawElement::Type::Text && !containerId.isEmpty() && e.containerId == containerId)
            return &e;
    }
    return nullptr;
}

QSet<QString> DrawScene::withBoundTexts(const QSet<QString> &ids) const
{
    QSet<QString> all = ids;
    for (const DrawElement &e : m_elements) {
        if (!e.containerId.isEmpty() && ids.contains(e.containerId))
            all << e.id;
    }
    return all;
}

QRectF DrawScene::boundsOf(const QSet<QString> &ids) const
{
    // QRectF::united ignore les cadres plats (trait horizontal) : calcul à la main.
    bool first = true;
    double left = 0, top = 0, right = 0, bottom = 0;
    for (const DrawElement &e : m_elements) {
        if (e.type == DrawElement::Type::Unknown || !ids.contains(e.id))
            continue;
        const QRectF b = e.bounds();
        left = first ? b.left() : std::min(left, b.left());
        top = first ? b.top() : std::min(top, b.top());
        right = first ? b.right() : std::max(right, b.right());
        bottom = first ? b.bottom() : std::max(bottom, b.bottom());
        first = false;
    }
    return {QPointF(left, top), QPointF(right, bottom)};
}

QRectF DrawScene::bounds() const
{
    QSet<QString> all;
    for (const DrawElement &e : m_elements)
        all << e.id;
    return boundsOf(all);
}

void DrawScene::setElements(const Elements &elements)
{
    m_elements = elements;
    Q_EMIT changed();
}

void DrawScene::update(const DrawElement &element)
{
    if (DrawElement *e = find(element.id)) {
        *e = element;
        layoutBoundTexts();
        Q_EMIT changed();
    }
}

void DrawScene::append(const DrawElement &element)
{
    m_elements << element;
    Q_EMIT changed();
}

void DrawScene::remove(const QSet<QString> &ids)
{
    const QSet<QString> all = withBoundTexts(ids);
    m_elements.removeIf([&](const DrawElement &e) { return all.contains(e.id); });
    // Les éléments restants ne doivent plus citer ceux qui sont partis.
    for (DrawElement &e : m_elements) {
        const QString key = QStringLiteral("boundElements");
        const QJsonArray bound = e.raw[key].toArray();
        QJsonArray kept;
        for (const QJsonValue &b : bound) {
            if (!all.contains(b[QLatin1StringView("id")].toString()))
                kept << b;
        }
        if (kept.size() != bound.size())
            e.raw[key] = kept;
        for (const QString &end : {QStringLiteral("startBinding"), QStringLiteral("endBinding")}) {
            if (all.contains(e.raw[end][QLatin1StringView("elementId")].toString()))
                e.raw[end] = QJsonValue::Null;
        }
    }
    Q_EMIT changed();
}

QSet<QString> DrawScene::insertCopies(const Elements &originals, QPointF offset)
{
    QHash<QString, QString> ids;
    for (const DrawElement &e : originals)
        ids.insert(e.id, QUuid::createUuid().toString(QUuid::Id128));
    QSet<QString> created;
    for (DrawElement e : originals) {
        e.id = ids.value(e.id);
        e.rect.translate(offset);
        e.containerId = ids.value(e.containerId);
        // Seuls les liens entre éléments copiés ensemble ont un sens.
        QJsonArray bound;
        for (const QJsonValue &b : e.raw[QLatin1StringView("boundElements")].toArray()) {
            QJsonObject link = b.toObject();
            const QString target = ids.value(link[QLatin1StringView("id")].toString());
            if (!target.isEmpty()) {
                link[QStringLiteral("id")] = target;
                bound << link;
            }
        }
        e.raw[QStringLiteral("boundElements")] = bound;
        for (const QString &end : {QStringLiteral("startBinding"), QStringLiteral("endBinding")}) {
            QJsonObject binding = e.raw[end].toObject();
            if (binding.isEmpty())
                continue;
            const QString target = ids.value(binding[QLatin1StringView("elementId")].toString());
            binding[QStringLiteral("elementId")] = target;
            e.raw[end] = target.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(binding);
        }
        created << e.id;
        m_elements << e;
    }
    Q_EMIT changed();
    return created;
}

void DrawScene::setBoundText(const QString &containerId, const QString &text, const DrawElement &style)
{
    DrawElement *container = find(containerId);
    if (!container || !container->isBox())
        return;
    const DrawElement *current = boundText(containerId);
    if (text.trimmed().isEmpty()) {
        if (current)
            remove({current->id});
        return;
    }
    DrawElement label = current ? *current : DrawElement::create(DrawElement::Type::Text);
    if (!current) {
        label.stroke = style.stroke;
        label.fontSize = style.fontSize;
        label.textAlign = QStringLiteral("center");
        label.containerId = containerId;
    }
    label.text = text;
    label.fitText();

    // La place utile d'une ellipse est le rectangle inscrit.
    const double room = container->type == DrawElement::Type::Ellipse ? std::numbers::sqrt2 : 1;
    QRectF box = container->rect;
    const QPointF centre = box.center();
    box.setWidth(std::max(box.width(), (label.rect.width() + 2 * TextPadding) * room));
    box.setHeight(std::max(box.height(), (label.rect.height() + 2 * TextPadding) * room));
    box.moveCenter(centre);
    container->rect = box;

    if (current) {
        *find(label.id) = label;
    } else {
        QJsonArray bound = container->raw[QLatin1StringView("boundElements")].toArray();
        bound << QJsonObject{{QStringLiteral("type"), QStringLiteral("text")},
                             {QStringLiteral("id"), label.id}};
        container->raw[QStringLiteral("boundElements")] = bound;
        // Juste au-dessus de sa forme dans l'empilement.
        m_elements.insert(container - m_elements.data() + 1, label);
    }
    layoutBoundTexts();
    Q_EMIT changed();
}

void DrawScene::layoutBoundTexts()
{
    for (qsizetype i = 0; i < m_elements.size(); ++i) {
        if (m_elements[i].containerId.isEmpty())
            continue;
        const DrawElement *container = std::as_const(*this).find(m_elements[i].containerId);
        if (!container || !container->isBox())
            continue;
        const QPointF centre = container->rect.center();
        const double angle = container->angle;
        m_elements[i].rect.moveCenter(centre);
        m_elements[i].angle = angle;
    }
}

void DrawScene::commit(const Elements &before)
{
    if (before == m_elements)
        return;
    m_undo << before;
    if (m_undo.size() > MaxUndo)
        m_undo.removeFirst();
    m_redo.clear();
    Q_EMIT changed();
}

void DrawScene::undo()
{
    if (m_undo.isEmpty())
        return;
    m_redo << m_elements;
    setElements(m_undo.takeLast());
}

void DrawScene::redo()
{
    if (m_redo.isEmpty())
        return;
    m_undo << m_elements;
    setElements(m_redo.takeLast());
}

void DrawScene::reset(const Elements &elements, const QJsonObject &root)
{
    m_root = root;
    m_saved = elements;
    m_undo.clear();
    m_redo.clear();
    setElements(elements);
}

void DrawScene::clear()
{
    reset({}, {});
}

bool DrawScene::fromJson(const QByteArray &data, QString *error)
{
    QJsonParseError parse;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parse);
    QJsonObject root = document.object();
    if (parse.error != QJsonParseError::NoError || !root[QLatin1StringView("elements")].isArray()) {
        *error = QStringLiteral("ce n'est pas un dessin Excalidraw");
        return false;
    }
    Elements elements;
    for (const QJsonValue &value : root.take(QLatin1StringView("elements")).toArray())
        elements << DrawElement::fromJson(value.toObject());
    reset(elements, root);
    return true;
}

QByteArray DrawScene::toJson() const
{
    QJsonObject root = m_root;
    if (root.isEmpty()) {
        root = QJsonObject{{QStringLiteral("type"), QStringLiteral("excalidraw")},
                           {QStringLiteral("version"), 2},
                           {QStringLiteral("source"), QStringLiteral("inkwell")},
                           {QStringLiteral("appState"), QJsonObject()},
                           {QStringLiteral("files"), QJsonObject()}};
    }
    QJsonArray elements;
    for (const DrawElement &e : m_elements)
        elements << e.toJson();
    root[QStringLiteral("elements")] = elements;
    return QJsonDocument(root).toJson();
}

bool DrawScene::load(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = file.errorString();
        return false;
    }
    return fromJson(file.readAll(), error);
}

bool DrawScene::save(const QString &path, QString *error)
{
    // Écriture atomique : l'ancien fichier reste entier si quelque chose échoue.
    const QByteArray data = toJson();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        *error = file.errorString();
        return false;
    }
    m_saved = m_elements;
    Q_EMIT changed();
    return true;
}
