#include "ui/MarkdownBrowser.h"

#include "editor/CodeFont.h"

#include <QAbstractTextDocumentLayout>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QKeyEvent>
#include <QResizeEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextTable>
#include <QTextDocument>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace {

constexpr int Margin = 12;
constexpr qint64 MaxImageFile = 20 * 1024 * 1024;
constexpr qint64 MaxImagePixels = 50'000'000;

// Cadre vide à la place d'une image refusée ou illisible.
QImage placeholder()
{
    QImage image(20, 20, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setPen(Qt::gray);
    painter.drawRect(2, 2, 15, 15);
    painter.drawLine(2, 17, 17, 2);
    return image;
}

// Ancre d'un titre selon GitHub : minuscules, ponctuation retirée, espaces en tirets.
QString slug(const QString &heading)
{
    QString out;
    for (const QChar c : heading.trimmed().toLower()) {
        if (c.isLetterOrNumber() || c.isMark() || c == QLatin1Char('-') || c == QLatin1Char('_'))
            out += c;
        else if (c.isSpace())
            out += QLatin1Char('-');
    }
    return out;
}

} // namespace

MarkdownBrowser::MarkdownBrowser(QWidget *parent)
    : QTextBrowser(parent)
    , m_resizeTimer(new QTimer(this))
{
    setOpenLinks(false);
    setOpenExternalLinks(false);
    setFrameShape(QFrame::NoFrame);
    document()->setDocumentMargin(Margin);
    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(150);
    connect(m_resizeTimer, &QTimer::timeout, this, &MarkdownBrowser::render);
}

void MarkdownBrowser::setTheme(const Theme &theme)
{
    QPalette pal = palette();
    pal.setColor(QPalette::Base, theme.panelBackground);
    pal.setColor(QPalette::Text, theme.foreground);
    pal.setColor(QPalette::Highlight, theme.selection);
    pal.setColor(QPalette::HighlightedText, theme.foreground);
    setPalette(pal);
    m_codeBackground = theme.background;
    const auto mix = [&theme](int percent) {   // texte fondu dans le fond de la page
        const QColor a = theme.foreground, b = theme.panelBackground;
        const auto channel = [percent](int x, int y) { return (x * percent + y * (100 - percent)) / 100; };
        return QColor(channel(a.red(), b.red()), channel(a.green(), b.green()), channel(a.blue(), b.blue()));
    };
    m_faint = mix(65);
    m_line = mix(25);
    if (!m_markdown.isEmpty())
        render();   // couleur des liens comprise
}

void MarkdownBrowser::showMarkdown(const QString &markdown, const QString &baseDir, const QString &rootDir)
{
    m_markdown = markdown;
    m_baseDir = baseDir;
    m_rootDir = rootDir;
    render();
}

void MarkdownBrowser::showText(const QString &text)
{
    m_markdown.clear();
    m_hasImages = false;
    m_resizeTimer->stop();
    setPlainText(text);
}

void MarkdownBrowser::render()
{
    const int scroll = verticalScrollBar()->value();
    m_hasImages = false;
    // HTML brut ignoré : montré en texte, jamais interprété.
    document()->setMarkdown(m_markdown, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub
                                                                        | QTextDocument::MarkdownNoHTML));
    styleCode();
    styleTables();
    styleQuotes();
    document()->documentLayout()->documentSize();   // mise en page faite : barre à jour
    verticalScrollBar()->setValue(scroll);
}

void MarkdownBrowser::styleCode()
{
    // Code du Markdown (Qt lui met la police à chasse fixe du système) : police du code, et
    // fond de l'éditeur pour le distinguer du texte.
    const QStringList families{CodeFont::font().family()};
    for (QTextBlock block = document()->begin(); block.isValid(); block = block.next()) {
        const QTextBlockFormat format = block.blockFormat();
        const bool codeBlock =
            format.hasProperty(QTextFormat::BlockCodeFence) || format.hasProperty(QTextFormat::BlockCodeLanguage);
        // Positions d'abord : changer un format pendant le parcours invalide l'itérateur.
        QList<std::pair<int, int>> ranges;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            if (const QTextFragment f = it.fragment(); codeBlock || f.charFormat().fontFixedPitch())
                ranges << std::pair(f.position(), f.position() + f.length());
        }
        QTextCursor cursor(document());
        QTextCharFormat code;
        code.setFontFamilies(families);
        code.setBackground(m_codeBackground);
        for (const auto &[from, to] : std::as_const(ranges)) {
            cursor.setPosition(from);
            cursor.setPosition(to, QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(code);
        }
        if (codeBlock) {
            cursor.setPosition(block.position());
            QTextBlockFormat back;
            back.setBackground(m_codeBackground);
            cursor.mergeBlockFormat(back);
        }
    }
}

void MarkdownBrowser::styleTables()
{
    const QList<QTextFrame *> frames = document()->rootFrame()->childFrames();
    for (QTextFrame *frame : frames) {
        auto *table = qobject_cast<QTextTable *>(frame);
        if (!table)
            continue;
        QTextTableFormat format = table->format();
        format.setBorderCollapse(true);
        format.setBorder(0);   // filets portés par les cellules
        format.setCellPadding(5);
        format.setCellSpacing(0);
        format.setTopMargin(8);
        format.setBottomMargin(8);
        table->setFormat(format);
        for (int row = 0; row < table->rows(); ++row) {
            for (int column = 0; column < table->columns(); ++column) {
                QTextTableCell cell = table->cellAt(row, column);
                QTextTableCellFormat lines = cell.format().toTableCellFormat();
                lines.setBorder(1);
                lines.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
                lines.setBorderBrush(m_line);
                lines.setPadding(5);
                cell.setFormat(lines);
            }
        }
        // Après un autre bloc, Qt laisse une ligne vide en tête de la première cellule.
        QTextCursor first = table->cellAt(0, 0).firstCursorPosition();
        if (first.block().text().isEmpty() && first.position() < table->cellAt(0, 0).lastPosition())
            first.deleteChar();
        QTextCharFormat bold;
        bold.setFontWeight(QFont::Bold);
        QTextBlockFormat flat;
        flat.setTopMargin(0);
        flat.setBottomMargin(0);
        for (int column = 0; column < table->columns(); ++column) {
            const QTextTableCell cell = table->cellAt(0, column);
            QTextCursor cursor = cell.firstCursorPosition();
            cursor.setPosition(cell.lastPosition(), QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(bold);
            cursor.mergeBlockFormat(flat);
        }
    }
}

void MarkdownBrowser::styleQuotes()
{
    QTextCharFormat faint;
    faint.setForeground(m_faint);
    faint.setFontItalic(true);
    for (QTextBlock block = document()->begin(); block.isValid(); block = block.next()) {
        if (block.blockFormat().intProperty(QTextFormat::BlockQuoteLevel) == 0)
            continue;
        QTextCursor cursor(block);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        cursor.mergeCharFormat(faint);
    }
}

QString MarkdownBrowser::localFile(const QUrl &url, const QString &baseDir, const QString &rootDir)
{
    const QString path = url.path(QUrl::FullyDecoded);
    if (!url.scheme().isEmpty() || !url.host().isEmpty() || path.isEmpty() || baseDir.isEmpty() || rootDir.isEmpty())
        return {};
    const QString root = QFileInfo(rootDir).canonicalFilePath();
    const QString &from = path.startsWith(QLatin1Char('/')) ? rootDir : baseDir;
    const QFileInfo info(from + QLatin1Char('/') + path);
    const QString file = info.canonicalFilePath();   // liens symboliques et « .. » résolus
    if (root.isEmpty() || file.isEmpty() || !QFileInfo(file).isFile())
        return {};
    const QString prefix = root.endsWith(QLatin1Char('/')) ? root : root + QLatin1Char('/');
    return file.startsWith(prefix) ? file : QString();
}

QVariant MarkdownBrowser::loadResource(int type, const QUrl &name)
{
    if (type != QTextDocument::ImageResource)
        return {};
    m_hasImages = true;
    const QString file = localFile(name, m_baseDir, m_rootDir);
    QImage image = file.isEmpty() ? QImage() : loadImage(file);
    // Jamais de résultat vide : Qt ouvrirait alors lui-même le chemin, sans contrôle.
    return image.isNull() ? placeholder() : image;
}

QImage MarkdownBrowser::loadImage(const QString &path) const
{
    if (QFileInfo(path).size() > MaxImageFile)
        return {};
    QImageReader reader(path);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    static const QList<QByteArray> allowed = {"png", "jpeg", "jpg", "gif", "webp", "bmp"};
    const QSize size = reader.canRead() && allowed.contains(reader.format()) ? reader.size() : QSize();
    if (size.isEmpty() || qint64(size.width()) * size.height() > MaxImagePixels)
        return {};
    const QImage image = reader.read();
    const int width = std::max(50, viewport()->width() - 2 * Margin);
    if (image.width() <= width)
        return image;
    // Image très plate : jamais moins d'un pixel de haut.
    const int height = std::max(1, int(qint64(image.height()) * width / image.width()));
    return image.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

bool MarkdownBrowser::scrollToHeading(const QString &anchor)
{
    QHash<QString, int> seen;   // titres identiques : « -1 », « -2 »…
    for (QTextBlock block = document()->begin(); block.isValid(); block = block.next()) {
        if (block.blockFormat().headingLevel() == 0)
            continue;
        const QString base = slug(block.text());
        const int count = seen[base]++;
        if ((count == 0 ? base : base + QLatin1Char('-') + QString::number(count)) != anchor.toLower())
            continue;
        verticalScrollBar()->setValue(int(document()->documentLayout()->blockBoundingRect(block).top()));
        return true;
    }
    return false;
}

void MarkdownBrowser::resizeEvent(QResizeEvent *event)
{
    QTextBrowser::resizeEvent(event);
    if (m_hasImages && event->size().width() != event->oldSize().width())
        m_resizeTimer->start();
}

bool MarkdownBrowser::event(QEvent *event)
{
    if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
        auto *key = static_cast<QKeyEvent *>(event);
        // ctrl-c et ctrl-a restent au texte (pas aux commandes de l'éditeur).
        if (event->type() == QEvent::ShortcutOverride && key->modifiers() == Qt::ControlModifier
            && (key->key() == Qt::Key_C || key->key() == Qt::Key_A)) {
            event->accept();
            return true;
        }
        if (key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier) {
            event->accept();
            if (event->type() == QEvent::KeyPress)
                Q_EMIT closeRequested();
            return true;
        }
    }
    return QTextBrowser::event(event);
}
