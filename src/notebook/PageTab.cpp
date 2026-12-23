#include "notebook/PageTab.h"

#include "editor/EditorTab.h"

#include <QApplication>
#include <QEvent>
#include <QScopedValueRollback>
#include <QTimer>

PageTab::PageTab(EditorTab *editor)
    : QObject(editor)
    , m_editor(editor)
    , m_readTimer(new QTimer(this))
    , m_writeTimer(new QTimer(this))
{
    m_readTimer->setSingleShot(true);
    m_writeTimer->setSingleShot(true);
    m_writeTimer->setInterval(Delay);
    connect(m_readTimer, &QTimer::timeout, this, &PageTab::read);
    connect(m_writeTimer, &QTimer::timeout, this, [this] {
        if (isBusy())
            m_writeTimer->start();
        else
            write();
    });
    // Texte changé par un autre chemin : fichier relu, copie de secours. Au tour suivant, un
    // remplacement passant par un texte intermédiaire.
    connect(m_editor, &QsciScintilla::textChanged, this, [this] {
        if (!m_syncing)
            m_readTimer->start();
    });
}

void PageTab::install(QWidget *page, QWidget *focus)
{
    m_page = page;
    m_focus = focus;
    m_page->hide();
    m_page->setGeometry(m_editor->rect());
    m_editor->installEventFilter(this);
    read();
}

void PageTab::remove()
{
    sync();
    m_syncing = true;   // la page se défait : plus rien à écrire
    m_editor->setTextHidden(false);
    m_editor->setFocusProxy(nullptr);
    delete m_page;
    delete this;
}

PageTab *PageTab::of(const EditorTab *editor)
{
    return editor ? editor->findChild<PageTab *>(Qt::FindDirectChildrenOnly) : nullptr;
}

bool PageTab::isActive() const
{
    return m_editor->isTextHidden();
}

void PageTab::pageChanged()
{
    if (!m_syncing)
        m_writeTimer->start();
}

void PageTab::setActive(bool active)
{
    const bool changed = active != isActive();
    const bool focused = m_editor->hasFocus() || m_page->isAncestorOf(QApplication::focusWidget());
    m_editor->setTextHidden(active);
    m_editor->setFocusProxy(active ? m_focus : nullptr);
    m_page->setVisible(active);
    if (active)
        m_page->raise();
    if (focused)
        m_editor->setFocus();
    if (changed)
        Q_EMIT activeChanged();
}

void PageTab::read()
{
    m_readTimer->stop();
    m_writeTimer->stop();
    const QScopedValueRollback<bool> guard(m_syncing, true);
    const QByteArray json = m_editor->text().toUtf8();
    if (isActive()) {
        if (toJson() == json)
            return;
        interrupt();
    }
    m_problem.clear();
    QString error;
    if (!fromJson(json, &error)) {
        m_problem = unreadable(error);
        setActive(false);
        Q_EMIT message(m_problem);
        return;
    }
    if (!isActive())
        aboutToShow();
    setActive(true);
}

void PageTab::write()
{
    m_writeTimer->stop();
    // Page pas encore relue : le texte, plus récent, l'emporte.
    if (!isActive() || m_readTimer->isActive())
        return;
    const QScopedValueRollback<bool> guard(m_syncing, true);
    const QString json = QString::fromUtf8(toJson());
    if (json != m_editor->text())
        m_editor->restoreText(json, m_editor->encoding());
}

void PageTab::sync()
{
    if (!isActive())
        return;
    const bool pending = isTyping() || m_writeTimer->isActive();
    finishInput();
    if (pending)   // sinon une page seulement regardée serait réécrite
        write();
}

bool PageTab::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_editor && event->type() == QEvent::Resize)
        m_page->setGeometry(m_editor->rect());
    return QObject::eventFilter(watched, event);
}
