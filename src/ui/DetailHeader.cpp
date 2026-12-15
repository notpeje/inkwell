#include "ui/DetailHeader.h"

#include "ui/ToolTip.h"

#include <QLabel>
#include <QVBoxLayout>

DetailHeader::DetailHeader(QWidget *parent)
    : QWidget(parent)
    , m_subject(new QLabel(this))
    , m_details(new QLabel(this))
{
    QFont bold = m_subject->font();
    bold.setBold(true);
    m_subject->setFont(bold);
    m_subject->setWordWrap(true);
    m_details->setForegroundRole(QPalette::PlaceholderText);
    for (QLabel *label : {m_subject, m_details}) {
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        // Un long texte ne doit pas élargir la page.
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 10, 12, 8);
    layout->setSpacing(4);
    layout->addWidget(m_subject);
    layout->addWidget(m_details);
    clear();
}

void DetailHeader::setTexts(const QString &subject, const QString &details)
{
    m_subject->setText(subject);
    m_subject->setVisible(!subject.isEmpty());
    m_details->setText(details);
    m_details->setToolTip(ToolTip::plain(details));   // coupé si la page est étroite
    m_details->setVisible(!details.isEmpty());
    setVisible(!subject.isEmpty() || !details.isEmpty());
}

QString DetailHeader::subject() const
{
    return m_subject->text();
}

QString DetailHeader::details() const
{
    return m_details->text();
}
