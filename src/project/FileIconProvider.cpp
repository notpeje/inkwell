#include "project/FileIconProvider.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QSet>

namespace {

enum class Shape { Folder, File, Image };

Shape shapeFor(const QString &key)
{
    if (key == QLatin1String("folder"))
        return Shape::Folder;
    return key == QLatin1String("image") ? Shape::Image : Shape::File;
}

// Moteur d'icône vectoriel : dessine le glyphe à la taille demandée.
class GlyphEngine : public QIconEngine
{
public:
    explicit GlyphEngine(Shape shape)
        : m_shape(shape)
    {
    }

    QIconEngine *clone() const override { return new GlyphEngine(m_shape); }   // propriété : QIcon
    QString key() const override { return QStringLiteral("inkwell-glyph"); }

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        // Grises, pour ne pas disputer l'attention aux noms ; ligne choisie : accent du thème.
        const QPalette palette = QGuiApplication::palette();
        QColor color = palette.color(QPalette::WindowText);
        color.setAlphaF(0.5f);
        if (mode == QIcon::Selected)
            color = palette.color(QPalette::Accent);
        if (mode == QIcon::Disabled)
            color.setAlphaF(0.35f);

        const qreal s = std::min(rect.width(), rect.height());
        const QPointF origin = QRectF(rect).center() - QPointF(s / 2, s / 2);
        auto at = [&](qreal x, qreal y) { return origin + QPointF(x, y) * (s / 16); };

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(color, 1.3 * s / 16, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        switch (m_shape) {
        case Shape::Folder: {
            // Onglet + corps, au trait, coins arrondis (cases de 16 px).
            QPainterPath path;
            path.moveTo(at(2, 4.5));
            path.quadTo(at(2, 3.5), at(3, 3.5));
            path.lineTo(at(6.2, 3.5));
            path.lineTo(at(7.7, 5.2));
            path.lineTo(at(13, 5.2));
            path.quadTo(at(14, 5.2), at(14, 6.2));
            path.lineTo(at(14, 12));
            path.quadTo(at(14, 13), at(13, 13));
            path.lineTo(at(3, 13));
            path.quadTo(at(2, 13), at(2, 12));
            path.closeSubpath();
            painter->drawPath(path);
            break;
        }
        case Shape::File:
        case Shape::Image: {
            // Page au coin plié.
            QPainterPath page;
            page.moveTo(at(4, 3));
            page.quadTo(at(4, 2), at(5, 2));
            page.lineTo(at(9, 2));
            page.lineTo(at(12, 5));
            page.lineTo(at(12, 13));
            page.quadTo(at(12, 14), at(11, 14));
            page.lineTo(at(5, 14));
            page.quadTo(at(4, 14), at(4, 13));
            page.closeSubpath();
            page.moveTo(at(9, 2));
            page.lineTo(at(9, 5));
            page.lineTo(at(12, 5));
            painter->drawPath(page);
            if (m_shape == Shape::Image) {
                // Montagne dans la page.
                painter->setPen(Qt::NoPen);
                painter->setBrush(color);
                painter->drawPolygon(QPolygonF{at(5.3, 12.3), at(7.2, 8.8), at(8.5, 10.6), at(9.2, 9.7), at(10.8, 12.3)});
            }
            break;
        }
        }
        painter->restore();
    }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap pm(size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(), size), mode, state);
        return pm;
    }

private:
    Shape m_shape;
};

bool isImage(const QString &suffix)
{
    static const QSet<QString> images = {
        QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("gif"),
        QStringLiteral("bmp"), QStringLiteral("svg"), QStringLiteral("webp"), QStringLiteral("ico"),
        QStringLiteral("xpm"), QStringLiteral("tif"), QStringLiteral("tiff")};
    return images.contains(suffix);
}

} // namespace

QString FileIconProvider::iconKey(const QFileInfo &info)
{
    if (info.isDir())
        return QStringLiteral("folder");
    if (isImage(info.suffix().toLower()))
        return QStringLiteral("image");
    return QStringLiteral("file");
}

QIcon FileIconProvider::iconFor(const QString &key) const
{
    const QMutexLocker lock(&m_mutex);
    auto it = m_cache.find(key);
    if (it == m_cache.end())
        it = m_cache.insert(key, QIcon(new GlyphEngine(shapeFor(key))));   // QIcon possède le moteur
    return it.value();
}

QIcon FileIconProvider::icon(IconType type) const
{
    return iconFor(type == Folder ? QStringLiteral("folder") : QStringLiteral("file"));
}

QIcon FileIconProvider::icon(const QFileInfo &info) const
{
    return iconFor(iconKey(info));
}
