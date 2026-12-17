#include "ui/PanelHeader.h"

#include "ui/PanelButton.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

PanelHeader::PanelHeader(const QString &closeToolTip, QWidget *parent)
    : QWidget(parent)
    , m_layout(new QHBoxLayout(this))
    , m_title(new QLabel(this))
    , m_summary(new QLabel(this))
    , m_close(new PanelButton(PanelButton::Glyph::Close, closeToolTip, this))
{
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    m_title->setTextFormat(Qt::PlainText);
    m_summary->setTextFormat(Qt::PlainText);
    m_summary->setForegroundRole(QPalette::PlaceholderText);
    m_summary->setWordWrap(true);

    auto *labels = new QVBoxLayout;
    labels->setSpacing(2);
    labels->addWidget(m_title);
    labels->addWidget(m_summary);
    m_layout->setContentsMargins(12, 10, 8, 8);
    m_layout->setSpacing(4);
    m_layout->addLayout(labels, 1);
    m_layout->addWidget(m_close, 0, Qt::AlignTop);
    connect(m_close, &PanelButton::clicked, this, &PanelHeader::closeRequested);
}

void PanelHeader::setTitle(const QString &title)
{
    m_title->setText(title);
}

QString PanelHeader::title() const
{
    return m_title->text();
}

void PanelHeader::setSummary(const QString &summary)
{
    m_summary->setText(summary);
}

QString PanelHeader::summary() const
{
    return m_summary->text();
}

void PanelHeader::addWidget(QWidget *widget)
{
    m_layout->insertWidget(m_layout->count() - 1, widget, 0, Qt::AlignTop);
}

void PanelHeader::setClosable(bool closable)
{
    m_close->setVisible(closable);
}
