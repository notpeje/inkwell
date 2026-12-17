#include "notebook/DrawingTab.h"

#include "draw/DrawCanvas.h"
#include "draw/DrawPage.h"
#include "editor/EditorTab.h"

#include <QApplication>
#include <QEvent>
#include <QScopedValueRollback>
#include <QTimer>

DrawingTab::DrawingTab(EditorTab *editor)
    : QObject(editor)
    , m_editor(editor)
    , m_page(new DrawPage(editor))
    , m_readTimer(new QTimer(this))
    , m_writeTimer(new QTimer(this))
{
    m_readTimer->setSingleShot(true);
    m_writeTimer->setSingleShot(true);
    m_writeTimer->setInterval(Delay);
    connect(m_readTimer, &QTimer::timeout, this, &DrawingTab::read);
    connect(m_writeTimer, &QTimer::timeout, this, [this] {
        if (m_page->canvas()->isBusy())
            m_writeTimer->start();
        else
            write();
    });
    connect(&m_page->canvas()->scene(), &DrawScene::changed, this, [this] {
        if (!m_syncing)
            m_writeTimer->start();
    });
    // Texte changé par un autre chemin : fichier relu, copie de secours. Au tour suivant, un
    // remplacement passant par un texte intermédiaire.
    connect(m_editor, &QsciScintilla::textChanged, this, [this] {
        if (!m_syncing)
            m_readTimer->start();
    });
    m_editor->installEventFilter(this);
    m_page->setGeometry(m_editor->rect());
    read();
}

void DrawingTab::remove()
{
    sync();
    m_page->canvas()->scene().disconnect(this);
    m_editor->setTextHidden(false);
    m_editor->setFocusProxy(nullptr);
    delete m_page;
    delete this;
}

bool DrawingTab::supports(const QString &path)
{
    return path.endsWith(suffix(), Qt::CaseInsensitive);
}

DrawingTab *DrawingTab::of(const EditorTab *editor)
{
    return editor ? editor->findChild<DrawingTab *>(Qt::FindDirectChildrenOnly) : nullptr;
}

bool DrawingTab::isActive() const
{
    return m_editor->isTextHidden();
}

void DrawingTab::setTheme(const Theme &theme)
{
    m_page->setTheme(theme);
}

void DrawingTab::setActive(bool active)
{
    const bool changed = active != isActive();
    const bool focused = m_editor->hasFocus() || m_page->isAncestorOf(QApplication::focusWidget());
    m_editor->setTextHidden(active);
    m_editor->setFocusProxy(active ? m_page->canvas() : nullptr);
    m_page->setVisible(active);
    if (active)
        m_page->raise();
    if (focused)
        m_editor->setFocus();
    if (changed)
        Q_EMIT activeChanged();
}

void DrawingTab::read()
{
    m_readTimer->stop();
    m_writeTimer->stop();
    const QScopedValueRollback<bool> guard(m_syncing, true);
    DrawCanvas *canvas = m_page->canvas();
    const QByteArray json = m_editor->text().toUtf8();
    if (isActive()) {
        if (canvas->scene().toJson() == json)
            return;
        if (canvas->isBusy())
            canvas->escape();
        canvas->finishText();
    }
    canvas->setSelection({});
    QString error;
    if (json.trimmed().isEmpty()) {   // dessin neuf
        canvas->scene().clear();
    } else if (!canvas->scene().fromJson(json, &error)) {
        setActive(false);
        Q_EMIT message(tr("Dessin illisible, montré comme texte : %1").arg(error));
        return;
    }
    if (!isActive())
        m_page->fitWhenShown();
    setActive(true);
}

void DrawingTab::write()
{
    m_writeTimer->stop();
    // Dessin pas encore relu : le texte, plus récent, l'emporte.
    if (!isActive() || m_readTimer->isActive())
        return;
    const QScopedValueRollback<bool> guard(m_syncing, true);
    const QString json = QString::fromUtf8(m_page->canvas()->scene().toJson());
    if (json != m_editor->text())
        m_editor->restoreText(json, m_editor->encoding());
}

void DrawingTab::sync()
{
    if (!isActive())
        return;
    DrawCanvas *canvas = m_page->canvas();
    const bool pending = canvas->isEditingText() || m_writeTimer->isActive();
    canvas->finishText();
    if (pending)   // sinon un dessin seulement regardé serait réécrit
        write();
}

bool DrawingTab::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_editor && event->type() == QEvent::Resize)
        m_page->setGeometry(m_editor->rect());
    return QObject::eventFilter(watched, event);
}
