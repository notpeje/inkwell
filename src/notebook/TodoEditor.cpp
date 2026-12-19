#include "notebook/TodoEditor.h"

#include "notebook/TodoList.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QRegularExpressionValidator>

TodoEditor::TodoEditor(QWidget *parent)
    : QWidget(parent)
    , m_tag(new QLineEdit(this))
    , m_text(new QLineEdit(this))
{
    setAutoFillBackground(true);
    m_tag->setPlaceholderText(tr("tag"));
    m_tag->setMaxLength(TodoList::TagLength);
    m_tag->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\S*")), m_tag));
    m_tag->setAlignment(Qt::AlignCenter);
    m_tag->setToolTip(tr("Tag, %1 caractères au plus ; vide : aucun").arg(TodoList::TagLength));
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    layout->addWidget(m_tag);
    layout->addWidget(m_text, 1);
    setFocusProxy(m_text);
    // Focus parti hors des deux champs (clic ailleurs) : la saisie est gardée.
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) {
        if (isVisible() && !isAncestorOf(now) && now != this)
            finish(true);
    });
}

void TodoEditor::setTagWidth(int width)
{
    m_tag->setFixedWidth(width);
}

void TodoEditor::finish(bool commit)
{
    if (m_finished)
        return;
    m_finished = true;
    Q_EMIT finished(commit);
}

bool TodoEditor::focusNextPrevChild(bool)
{
    (m_tag->hasFocus() ? m_text : m_tag)->setFocus(Qt::TabFocusReason);
    return true;
}

void TodoEditor::keyPressEvent(QKeyEvent *event)
{
    // Touches laissées par les champs : entrée et échap y arrivent.
    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        finish(true);
        break;
    case Qt::Key_Escape:
        finish(false);
        break;
    default:
        break;
    }
    event->accept();
}
