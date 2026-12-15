// Tests de RoundedPanel : coins de la couleur du fond, centre du panneau intact, coins qui
// suivent la taille et laissent passer la souris, fond distinct des panneaux pour chaque thème.

#include "editor/Theme.h"
#include "editor/ThemeCatalog.h"
#include "ui/RoundedPanel.h"

#include <QApplication>
#include <QTest>

class TestRoundedPanel : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void coins()
    {
        QApplication::setPalette(Theme::byName(QStringLiteral("dracula")).applicationPalette());
        QWidget panel;
        panel.resize(100, 80);
        RoundedPanel::install(&panel);
        const QColor base = QApplication::palette().color(QPalette::Base);
        auto check = [&] {
            const QImage image = panel.grab().toImage();
            const int right = panel.width() - 1;
            const int bottom = panel.height() - 1;
            for (const QPoint &p : {QPoint(0, 0), QPoint(right, 0), QPoint(0, bottom), QPoint(right, bottom)})
                QCOMPARE(image.pixel(p), RoundedPanel::backdrop().rgb());
            QCOMPARE(image.pixelColor(panel.rect().center()), base);
            QCOMPARE(image.pixelColor(right / 2, 0), base);   // bords droits
        };
        check();
        panel.show();
        panel.resize(160, 120);
        check();
        // Un enfant ajouté ensuite ne recouvre pas les coins, une fois le panneau montré.
        panel.hide();
        QWidget child(&panel);
        child.setAutoFillBackground(true);
        child.resize(panel.size());
        panel.show();
        check();
    }

    void sourisEtFocus()
    {
        QWidget panel;
        panel.resize(100, 80);
        RoundedPanel::install(&panel);
        QCOMPARE(panel.childAt(1, 1), nullptr);
        for (const QWidget *corner : panel.findChildren<RoundedPanel *>())
            QCOMPARE(corner->focusPolicy(), Qt::NoFocus);
    }

    void fondDistinct()
    {
        for (const QString &id : ThemeCatalog::ids()) {
            const Theme theme = Theme::byName(id);
            QApplication::setPalette(theme.applicationPalette());
            const QColor back = RoundedPanel::backdrop();
            QVERIFY2(back.lightness() < theme.panelBackground.lightness(), qPrintable(id));
            QVERIFY2(back.lightness() < theme.background.lightness(), qPrintable(id));
        }
    }
};

QTEST_MAIN(TestRoundedPanel)
#include "tst_roundedpanel.moc"
