// Tests d'AppStyle : bouton de fermeture des onglets sobre (pas de rouge), plus net au survol.

#include "editor/Theme.h"
#include "editor/ThemeCatalog.h"
#include "ui/AppStyle.h"

#include <QImage>
#include <QPainter>
#include <QStyleOption>
#include <QTest>

namespace {

// Dessine le bouton de fermeture sur le fond du thème ; renvoie l'image.
QImage drawClose(const AppStyle &style, const Theme &theme, QStyle::State state)
{
    QImage image(16, 16, QImage::Format_ARGB32);
    image.fill(theme.windowBackground);
    QStyleOption opt;
    opt.rect = image.rect();
    opt.palette = theme.applicationPalette();
    opt.state = QStyle::State_Enabled | state;
    QPainter p(&image);
    style.drawPrimitive(QStyle::PE_IndicatorTabClose, &opt, &p);
    return image;
}

// Plus grand écart de luminosité avec le fond, et présence de rouge vif.
int maxContrast(const QImage &image, const QColor &background, bool *reddish)
{
    int best = 0;
    *reddish = false;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor c = image.pixelColor(x, y);
            best = std::max(best, std::abs(c.lightness() - background.lightness()));
            if (c.red() - std::max(c.green(), c.blue()) > 60)
                *reddish = true;
        }
    }
    return best;
}

} // namespace

class TestAppStyle : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void boutonDeFermetureSobre_data()
    {
        QTest::addColumn<QString>("id");
        for (const QString &id : ThemeCatalog::ids())
            QTest::newRow(qPrintable(id)) << id;
    }
    void boutonDeFermetureSobre()
    {
        QFETCH(QString, id);
        AppStyle style;
        const Theme theme = Theme::byName(id);
        bool red = false;
        const int idle = maxContrast(drawClose(style, theme, QStyle::State_Selected), theme.windowBackground, &red);
        QVERIFY(!red);
        const int background = maxContrast(drawClose(style, theme, {}), theme.windowBackground, &red);
        QVERIFY(!red);
        const int hovered =
            maxContrast(drawClose(style, theme, QStyle::State_Raised | QStyle::State_Selected), theme.windowBackground, &red);
        QVERIFY(!red);
        QVERIFY(background > 0);       // visible, même sur un onglet d'arrière-plan
        QVERIFY(background < idle);    // plus discret que sur l'onglet courant
        QVERIFY(idle < hovered);       // plus net au survol
    }
};

QTEST_MAIN(TestAppStyle)
#include "tst_appstyle.moc"
