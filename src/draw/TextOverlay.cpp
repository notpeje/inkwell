#include "draw/TextOverlay.h"

#include "draw/HandFont.h"

#include <QKeyEvent>
#include <QMimeData>
#include <QTextBlockFormat>
#include <QTextCursor>

TextOverlay::TextOverlay(QWidget *parent) : QTextEdit(parent)
{
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setLineWrapMode(QTextEdit::NoWrap);
    setAcceptRichText(false);
    setTabChangesFocus(false);
    viewport()->setAutoFillBackground(false);
    document()->setDocumentMargin(0);
    hide();
    connect(this, &QTextEdit::textChanged, this, &TextOverlay::fit);
}

void TextOverlay::start(const QString &text, QPointF anchor, double pixelSize, const QColor &color, bool centred)
{
    m_anchor = anchor;
    m_pixelSize = pixelSize;
    m_centred = centred;
    QPalette colors = palette();
    colors.setColor(QPalette::Text, color);
    colors.setColor(QPalette::Base, Qt::transparent);
    setPalette(colors);
    setFont(HandFont::font(pixelSize));
    setPlainText(text);

    QTextBlockFormat format;
    format.setLineHeight(pixelSize * HandFont::LineHeight, QTextBlockFormat::FixedHeight);
    format.setAlignment(centred ? Qt::AlignHCenter : Qt::AlignLeft);
    QTextCursor cursor(document());
    cursor.select(QTextCursor::Document);
    cursor.mergeBlockFormat(format);
    selectAll();
    fit();
    show();
    raise();
    setFocus();
}

void TextOverlay::fit()
{
    // Un peu de place d'avance pour la lettre suivante et le curseur.
    const QSizeF size = HandFont::textSize(toPlainText(), m_pixelSize) + QSizeF(m_pixelSize, 4);
    const QPointF corner = m_centred ? m_anchor - QPointF(size.width() / 2, (size.height() - 4) / 2) : m_anchor;
    setGeometry(QRectF(corner, size).toAlignedRect());
}

void TextOverlay::keyPressEvent(QKeyEvent *event)
{
    const bool enter = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;
    if (event->key() == Qt::Key_Escape || (enter && event->modifiers() & Qt::ControlModifier)) {
        Q_EMIT finished();
        return;
    }
    QTextEdit::keyPressEvent(event);
}

void TextOverlay::focusOutEvent(QFocusEvent *event)
{
    QTextEdit::focusOutEvent(event);
    if (event->reason() != Qt::PopupFocusReason)   // menu du clic droit
        Q_EMIT finished();
}

void TextOverlay::insertFromMimeData(const QMimeData *source)
{
    insertPlainText(source->text());
}
