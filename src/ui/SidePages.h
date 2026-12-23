#pragma once

// Pages à droite des éditeurs (résultats, Git, aperçu, IA, terminal) dans leur séparateur :
// une seule visible à la fois. Les pages sont créées ailleurs, au premier usage.

#include <QList>
#include <QObject>
#include <QPalette>

#include <functional>

class QSplitter;

class SidePages : public QObject
{
    Q_OBJECT

public:
    // splitter : éditeurs en premier, pages ensuite.
    explicit SidePages(QSplitter *splitter, QObject *parent = nullptr);

    QSplitter *splitter() const { return m_splitter; }   // parent des pages
    // Ajoute une page, cachée et arrondie. role : voir RoundedPanel. hide : ce qui la cache
    // quand une autre prend sa place (vide : QWidget::hide).
    void add(QWidget *page, QPalette::ColorRole role = QPalette::Base, std::function<void()> hide = {});
    // Montre la page à la place des autres. width : voir resize.
    void open(QWidget *page, int width = 0);
    void close(QWidget *page);   // nullptr accepté
    void hideOthers(const QWidget *keep);
    // Largeur de la page : width, ou deux cinquièmes de la place (0).
    void resize(QWidget *page, int width = 0);

Q_SIGNALS:
    // Une page qui avait le focus vient d'être cachée.
    void focusReleased();

private:
    struct Page
    {
        QWidget *widget;
        std::function<void()> hide;
    };

    QSplitter *m_splitter;
    QList<Page> m_pages;
};
