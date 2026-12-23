#include "ui/SidePages.h"

#include "ui/RoundedPanel.h"

#include <QApplication>
#include <QSplitter>

#include <algorithm>

SidePages::SidePages(QSplitter *splitter, QObject *parent)
    : QObject(parent)
    , m_splitter(splitter)
{
}

void SidePages::add(QWidget *page, QPalette::ColorRole role, std::function<void()> hide)
{
    page->hide();   // sinon montrée par addWidget
    RoundedPanel::install(page, role);
    m_splitter->addWidget(page);
    m_splitter->setStretchFactor(m_splitter->indexOf(page), 2);
    m_pages.append({page, std::move(hide)});
}

void SidePages::open(QWidget *page, int width)
{
    hideOthers(page);
    if (!page->isHidden())
        return;
    page->show();
    resize(page, width);
}

void SidePages::close(QWidget *page)
{
    if (!page)
        return;
    const bool hadFocus = page->isAncestorOf(QApplication::focusWidget());
    page->hide();
    if (hadFocus)
        Q_EMIT focusReleased();
}

void SidePages::hideOthers(const QWidget *keep)
{
    bool hadFocus = false;
    for (const Page &page : std::as_const(m_pages)) {
        if (page.widget == keep || page.widget->isHidden())
            continue;
        hadFocus = hadFocus || page.widget->isAncestorOf(QApplication::focusWidget());
        if (page.hide)
            page.hide();
        else
            page.widget->hide();
    }
    if (hadFocus)
        Q_EMIT focusReleased();
}

void SidePages::resize(QWidget *page, int width)
{
    // Tailles données pour chaque page du séparateur (les cachées comptent aussi).
    const int total = m_splitter->width();
    QList<int> sizes(m_splitter->count(), 0);
    // Fenêtre rétrécie entre-temps : les éditeurs gardent au moins un cinquième.
    const int side = width > 0 ? std::min(width, total * 4 / 5) : total - total * 3 / 5;
    sizes[0] = total - side - m_splitter->handleWidth();
    sizes[m_splitter->indexOf(page)] = side;
    m_splitter->setSizes(sizes);
}
