// SidePages : une page à la fois à droite des éditeurs, focus et largeurs.

#include "ui/SidePages.h"

#include <QLineEdit>
#include <QSignalSpy>
#include <QSplitter>
#include <QTest>

class TestSidePages : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_splitter = std::make_unique<QSplitter>();
        m_editor = new QLineEdit(m_splitter.get());
        m_splitter->addWidget(m_editor);
        m_pages = new SidePages(m_splitter.get(), m_splitter.get());
        m_splitter->resize(1000, 400);
        m_splitter->show();
        QVERIFY(QTest::qWaitForWindowActive(m_splitter.get()));
        m_first = new QLineEdit(m_splitter.get());
        m_second = new QLineEdit(m_splitter.get());
    }

    void uneSeulePage()
    {
        int hidden = 0;
        m_pages->add(m_first, QPalette::Base, [this, &hidden] {
            ++hidden;
            m_first->hide();
        });
        m_pages->add(m_second);
        QVERIFY(m_first->isHidden());
        QVERIFY(m_second->isHidden());
        m_pages->open(m_first);
        QVERIFY(m_first->isVisible());
        QCOMPARE(hidden, 0);
        m_pages->open(m_second);
        QVERIFY(m_first->isHidden());
        QVERIFY(m_second->isVisible());
        QCOMPARE(hidden, 1);
        m_pages->close(nullptr);
        m_pages->close(m_second);
        QVERIFY(m_second->isHidden());
    }

    void focusRendu()
    {
        m_pages->add(m_first);
        m_pages->add(m_second);
        QSignalSpy released(m_pages, &SidePages::focusReleased);
        m_editor->setFocus();
        m_pages->open(m_first);
        m_pages->open(m_second);
        QCOMPARE(released.size(), 0);   // focus resté à l'éditeur
        m_second->setFocus();
        m_pages->open(m_first);
        QCOMPARE(released.size(), 1);
        m_first->setFocus();
        m_pages->close(m_first);
        QCOMPARE(released.size(), 2);
    }

    void largeurs()
    {
        m_pages->add(m_first);
        m_pages->add(m_second);
        m_pages->open(m_first);
        // Poignée du séparateur comptée au tour suivant.
        QTRY_VERIFY(qAbs(m_first->width() - 400) <= 2);
        m_pages->open(m_second, 300);
        QTRY_VERIFY(qAbs(m_second->width() - 300) <= 2);
        m_splitter->setSizes({500, 0, 500});
        m_pages->open(m_second, 300);   // déjà montrée : largeur choisie gardée
        QVERIFY(m_second->width() > 450);
        m_pages->resize(m_second, 5000);   // un cinquième au moins aux éditeurs
        QVERIFY(m_editor->width() >= 180);
    }

private:
    std::unique_ptr<QSplitter> m_splitter;
    QLineEdit *m_editor = nullptr;
    QLineEdit *m_first = nullptr;
    QLineEdit *m_second = nullptr;
    SidePages *m_pages = nullptr;
};

QTEST_MAIN(TestSidePages)
#include "tst_sidepages.moc"
