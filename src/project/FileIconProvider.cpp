#include "project/FileIconProvider.h"

#include "editor/LexerFactory.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QSet>

namespace {

enum class Shape { Folder, File, Image, Label };

struct Glyph
{
    Shape shape;
    QString label;   // pour Shape::Label
    QColor color;    // invalide : gris de la palette
};

// Étiquette et couleur par langage (couleurs moyennes, lisibles sur fond clair et sombre).
Glyph glyphFor(const QString &key)
{
    static const QHash<QString, std::pair<const char *, QRgb>> labels = {
        {QStringLiteral("python"), {"py", 0x4f8fd6}},
        {QStringLiteral("c"), {"C", 0x8fa3c8}},
        {QStringLiteral("cpp"), {"C", 0xe8608a}},
        {QStringLiteral("java"), {"J", 0xe0862e}},
        {QStringLiteral("javascript"), {"JS", 0xd9bd3c}},
        {QStringLiteral("json"), {"{}", 0xd6a93e}},
        {QStringLiteral("yaml"), {"Y", 0xd45f5f}},
        {QStringLiteral("ansible"), {"A", 0xc8505a}},
        {QStringLiteral("toml"), {"T", 0xc4824f}},
        {QStringLiteral("ini"), {"≡", 0x9aa3ad}},
        {QStringLiteral("bash"), {"$", 0x7fbf5a}},
        {QStringLiteral("cmake"), {"cm", 0x4fb0c6}},
        {QStringLiteral("makefile"), {"mk", 0xb39a6e}},
        {QStringLiteral("markdown"), {"md", 0x6aa0d8}},
        {QStringLiteral("html"), {"<>", 0xe5704a}},
        {QStringLiteral("xml"), {"<>", 0x5fae9c}},
        {QStringLiteral("css"), {"#", 0x9b72d4}},
        {QStringLiteral("sql"), {"db", 0xd0a65a}},
    };
    if (key == QLatin1String("folder"))
        return {Shape::Folder, {}, {}};
    if (key == QLatin1String("image"))
        return {Shape::Image, {}, QColor(0x5fae6a)};
    const auto it = labels.constFind(key);
    if (it == labels.constEnd())
        return {Shape::File, {}, {}};
    return {Shape::Label, QString::fromUtf8(it->first), QColor::fromRgb(it->second)};
}

// Moteur d'icône vectoriel : dessine le glyphe à la taille demandée.
class GlyphEngine : public QIconEngine
{
public:
    explicit GlyphEngine(Glyph glyph)
        : m_glyph(std::move(glyph))
    {
    }

    QIconEngine *clone() const override { return new GlyphEngine(m_glyph); }   // propriété : QIcon
    QString key() const override { return QStringLiteral("inkwell-glyph"); }

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        QColor grey = QGuiApplication::palette().color(QPalette::WindowText);
        grey.setAlphaF(0.55f);
        QColor color = m_glyph.color.isValid() ? m_glyph.color : grey;
        if (mode == QIcon::Disabled)
            color.setAlphaF(0.35f);

        const QRectF r = QRectF(rect).adjusted(rect.width() * 0.06, rect.height() * 0.06,
                                               -rect.width() * 0.06, -rect.height() * 0.06);
        const qreal s = std::min(r.width(), r.height());
        const QRectF box(r.center().x() - s / 2, r.center().y() - s / 2, s, s);
        const qreal pen = std::max<qreal>(1.0, s / 14);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        switch (m_glyph.shape) {
        case Shape::Folder: {
            // Onglet + corps, plein estompé et contour.
            QPainterPath path;
            const qreal top = box.top() + s * 0.2;
            path.moveTo(box.left() + s * 0.05, top);
            path.lineTo(box.left() + s * 0.38, top);
            path.lineTo(box.left() + s * 0.48, top + s * 0.11);
            path.lineTo(box.right() - s * 0.05, top + s * 0.11);
            path.lineTo(box.right() - s * 0.05, box.bottom() - s * 0.14);
            path.lineTo(box.left() + s * 0.05, box.bottom() - s * 0.14);
            path.closeSubpath();
            QColor fill = color;
            fill.setAlphaF(color.alphaF() * 0.35f);
            painter->setBrush(fill);
            painter->setPen(QPen(color, pen, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawPath(path);
            break;
        }
        case Shape::File:
        case Shape::Image: {
            // Page au coin plié.
            const qreal fold = s * 0.25;
            const qreal left = box.left() + s * 0.17;
            const qreal right = box.right() - s * 0.17;
            QPainterPath page;
            page.moveTo(left, box.top() + s * 0.06);
            page.lineTo(right - fold, box.top() + s * 0.06);
            page.lineTo(right, box.top() + s * 0.06 + fold);
            page.lineTo(right, box.bottom() - s * 0.06);
            page.lineTo(left, box.bottom() - s * 0.06);
            page.closeSubpath();
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(color, pen, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawPath(page);
            if (m_glyph.shape == Shape::Image) {
                // Montagne dans la page.
                QPainterPath hill;
                hill.moveTo(left + s * 0.06, box.bottom() - s * 0.16);
                hill.lineTo(left + s * 0.24, box.bottom() - s * 0.4);
                hill.lineTo(left + s * 0.36, box.bottom() - s * 0.28);
                hill.lineTo(left + s * 0.44, box.bottom() - s * 0.36);
                hill.lineTo(right - s * 0.06, box.bottom() - s * 0.16);
                hill.closeSubpath();
                painter->setPen(Qt::NoPen);
                painter->setBrush(color);
                painter->drawPath(hill);
            }
            break;
        }
        case Shape::Label: {
            QFont font = QGuiApplication::font();
            font.setBold(true);
            font.setPixelSize(std::max(6, qRound(s * (m_glyph.label.size() > 1 ? 0.72 : 0.85))));
            // Réduire si l'étiquette déborde.
            const QFontMetricsF fm(font);
            const qreal width = fm.horizontalAdvance(m_glyph.label);
            if (width > box.width())
                font.setPixelSize(std::max(5, qRound(font.pixelSize() * box.width() / width)));
            painter->setFont(font);
            painter->setPen(color);
            painter->drawText(box, Qt::AlignCenter, m_glyph.label);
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
    Glyph m_glyph;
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
    // Chemin entier : un YAML d'Ansible se reconnaît à ses dossiers (roles/x/tasks…).
    const QString language = LexerFactory::languageForFile(info.filePath());
    if (!language.isEmpty())
        return language;
    return QStringLiteral("file");
}

QIcon FileIconProvider::iconFor(const QString &key) const
{
    const QMutexLocker lock(&m_mutex);
    auto it = m_cache.find(key);
    if (it == m_cache.end())
        it = m_cache.insert(key, QIcon(new GlyphEngine(glyphFor(key))));   // QIcon possède le moteur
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
