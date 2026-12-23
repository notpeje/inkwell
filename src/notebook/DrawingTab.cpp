#include "notebook/DrawingTab.h"

#include "draw/DrawCanvas.h"
#include "draw/DrawPage.h"
#include "editor/EditorTab.h"

DrawingTab::DrawingTab(EditorTab *editor)
    : PageTab(editor)
    , m_page(new DrawPage(editor))
{
    connect(&m_page->canvas()->scene(), &DrawScene::changed, this, &DrawingTab::pageChanged);
    install(m_page, m_page->canvas());
}

bool DrawingTab::supports(const QString &path)
{
    return path.endsWith(suffix(), Qt::CaseInsensitive);
}

DrawingTab *DrawingTab::of(const EditorTab *editor)
{
    return qobject_cast<DrawingTab *>(PageTab::of(editor));
}

void DrawingTab::setTheme(const Theme &theme)
{
    m_page->setTheme(theme);
}

bool DrawingTab::runCommand(const QString &id)
{
    return m_page->runCommand(id);
}

QByteArray DrawingTab::toJson() const
{
    return m_page->canvas()->scene().toJson();
}

bool DrawingTab::fromJson(const QByteArray &json, QString *error)
{
    DrawCanvas *canvas = m_page->canvas();
    canvas->setSelection({});
    if (!json.trimmed().isEmpty())
        return canvas->scene().fromJson(json, error);
    canvas->scene().clear();   // dessin neuf
    return true;
}

QString DrawingTab::unreadable(const QString &error) const
{
    return tr("Dessin illisible, montré comme texte : %1").arg(error);
}

bool DrawingTab::isBusy() const
{
    return m_page->canvas()->isBusy();
}

bool DrawingTab::isTyping() const
{
    return m_page->canvas()->isEditingText();
}

void DrawingTab::finishInput()
{
    m_page->canvas()->finishText();
}

void DrawingTab::interrupt()
{
    if (isBusy())
        m_page->canvas()->escape();
    finishInput();
}

void DrawingTab::aboutToShow()
{
    m_page->fitWhenShown();
}
