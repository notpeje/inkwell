// Tests d'AppStyle : bouton de fermeture des onglets sobre (pas de rouge), plus net au survol,
// caché sur les onglets d'arrière-plan ; barres de défilement sans flèches ; lignes aérées.

#include "editor/Theme.h"
#include "editor/ThemeCatalog.h"
#include "ui/AppStyle.h"

#include <QImage>
#include <QPainter>
#include <QScrollBar>
#include <QStyleOption>
#include <QTabBar>
#include <QTest>
#include <QTreeWidget>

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

    void croixCacheeEnArrierePlan()
    {
        AppStyle style;
        QTabBar bar;
        QWidget button(&bar);
        auto drawn = [&](QStyle::State state) {
            QImage image(16, 16, QImage::Format_ARGB32);
            image.fill(Qt::transparent);
            const QImage empty = image;
            QStyleOption opt;
            opt.rect = image.rect();
            opt.state = QStyle::State_Enabled | state;
            {
                QPainter p(&image);
                style.drawPrimitive(QStyle::PE_IndicatorTabClose, &opt, &p, &button);
            }
            return image != empty;
        };
        QVERIFY(!drawn({}));
        QVERIFY(drawn(QStyle::State_Selected));
        QVERIFY(drawn(QStyle::State_Raised));
    }

    void barreDeDefilementSansFleches()
    {
        AppStyle style;
        QStyleOptionSlider opt;
        opt.rect = QRect(0, 0, 12, 200);
        opt.orientation = Qt::Vertical;
        opt.minimum = 0;
        opt.maximum = 300;
        opt.pageStep = 100;
        auto part = [&](QStyle::SubControl control) {
            return style.subControlRect(QStyle::CC_ScrollBar, &opt, control);
        };
        QVERIFY(part(QStyle::SC_ScrollBarAddLine).isEmpty());
        QVERIFY(part(QStyle::SC_ScrollBarSubLine).isEmpty());
        QCOMPARE(part(QStyle::SC_ScrollBarGroove), opt.rect);
        QCOMPARE(part(QStyle::SC_ScrollBarSlider), QRect(0, 0, 12, 50));   // un quart visible
        opt.sliderPosition = 300;
        QCOMPARE(part(QStyle::SC_ScrollBarSlider).bottom(), opt.rect.bottom());
        // Très long fichier : la poignée reste attrapable, sans débordement de calcul.
        opt.maximum = 2000000000;
        opt.sliderPosition = 0;
        QVERIFY(part(QStyle::SC_ScrollBarSlider).height() >= 20);
        // Rien à faire défiler : la poignée occupe tout.
        opt.maximum = 0;
        QCOMPARE(part(QStyle::SC_ScrollBarSlider), opt.rect);
    }

    void barreDeDefilementALaSouris()
    {
        AppStyle style;
        QScrollBar bar(Qt::Vertical);
        bar.setStyle(&style);
        bar.setRange(0, 100);
        bar.setPageStep(10);
        bar.resize(12, 300);
        bar.show();
        QTest::mouseClick(&bar, Qt::LeftButton, {}, QPoint(6, 290));   // sous la poignée : une page
        QCOMPARE(bar.value(), 10);
    }

    void lignesAerees()
    {
        AppStyle style;
        QTreeWidget plain, airy;
        for (QTreeWidget *tree : {&plain, &airy}) {
            tree->setStyle(&style);
            new QTreeWidgetItem(tree, {QStringLiteral("a")});
        }
        AppStyle::setAiry(&airy);
        const int airyHeight = airy.visualItemRect(airy.topLevelItem(0)).height();
        QVERIFY(airyHeight > plain.visualItemRect(plain.topLevelItem(0)).height());
        QVERIFY(airyHeight >= airy.fontMetrics().height() + 10);
    }
};

QTEST_MAIN(TestAppStyle)
#include "tst_appstyle.moc"
