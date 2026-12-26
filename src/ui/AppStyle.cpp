#include "ui/AppStyle.h"

#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QPainter>
#include <QStyleFactory>
#include <QStyleOption>
#include <QTabBar>

#include <algorithm>

namespace {

constexpr char AiryProperty[] = "inkwellAiry";
constexpr char TabInsetProperty[] = "inkwellTabInset";
constexpr char DimmedProperty[] = "inkwellDimmed";
constexpr int ScrollBarExtent = 12;
constexpr int ScrollBarMinimum = 32;   // longueur minimale de la poignée

bool isAiry(const QWidget *widget)
{
    return widget && widget->property(AiryProperty).toBool();
}

bool isDimmed(const QWidget *widget)
{
    return widget && widget->property(DimmedProperty).toBool();
}

void fillRounded(QPainter *painter, const QRectF &rect, qreal radius, const QColor &color)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(color);
    painter->drawRoundedRect(rect, radius, radius);
    painter->restore();
}

void fillOutlined(QPainter *painter, const QRect &rect, const QColor &fill, const QColor &outline)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(outline, 1));
    painter->setBrush(fill);
    painter->drawRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
    painter->restore();
}

// La souris est-elle sur l'onglet auquel appartient ce bouton ?
bool isTabHovered(const QWidget *button)
{
    const auto *bar = button ? qobject_cast<const QTabBar *>(button->parentWidget()) : nullptr;
    if (!bar || !bar->underMouse())
        return false;
    const int tab = bar->tabAt(bar->mapFromGlobal(QCursor::pos()));
    return tab >= 0 && tab == bar->tabAt(button->geometry().center());
}

} // namespace

AppStyle::AppStyle()
    : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion")))   // le proxy possède Fusion
{
}

void AppStyle::setAiry(QWidget *view)
{
    view->setProperty(AiryProperty, true);
}

void AppStyle::setTabInset(QWidget *tabs, int inset)
{
    tabs->setProperty(TabInsetProperty, inset);
    QEvent change(QEvent::StyleChange);   // QTabWidget refait alors sa mise en page
    QCoreApplication::sendEvent(tabs, &change);
}

void AppStyle::setTabsDimmed(QWidget *tabBar, bool dimmed)
{
    if (isDimmed(tabBar) == dimmed)
        return;
    tabBar->setProperty(DimmedProperty, dimmed);
    tabBar->update();
}

QColor AppStyle::blend(const QColor &under, const QColor &over, qreal ratio)
{
    auto mix = [ratio](int a, int b) { return qRound(a + (b - a) * ratio); };
    return QColor(mix(under.red(), over.red()), mix(under.green(), over.green()), mix(under.blue(), over.blue()));
}

void AppStyle::drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                             const QWidget *widget) const
{
    switch (element) {
    case PE_IndicatorTabClose:
        drawTabClose(option, painter, widget);
        return;
    case PE_PanelStatusBar:
    case PE_FrameTabBarBase:
        return;   // ni fond ni filet
    case PE_PanelScrollAreaCorner:
        painter->fillRect(option->rect, option->palette.color(QPalette::Base));
        return;
    case PE_PanelItemViewRow:
    case PE_PanelItemViewItem:
    case PE_FrameFocusRect:
        if (isAiry(widget))
            return;   // la vue dessine sa sélection
        break;
    case PE_PanelMenu:
        painter->fillRect(option->rect, option->palette.color(QPalette::Base));
        return;
    case PE_FrameMenu:
        painter->save();
        painter->setPen(blend(option->palette.color(QPalette::Base), option->palette.color(QPalette::Text), 0.18));
        painter->drawRect(option->rect.adjusted(0, 0, -1, -1));
        painter->restore();
        return;
    case PE_PanelLineEdit:
        if (const auto *frame = qstyleoption_cast<const QStyleOptionFrame *>(option); frame && frame->lineWidth > 0) {
            const QColor back = option->palette.color(QPalette::AlternateBase);
            fillOutlined(painter, option->rect, back,
                         option->state & State_HasFocus ? option->palette.color(QPalette::Accent)
                                                        : blend(back, option->palette.color(QPalette::Text), 0.18));
            return;
        }
        break;
    case PE_PanelButtonCommand:
    case PE_PanelButtonTool: {
        // Plat : teinté s'il est coché, un peu plus au survol et enfoncé.
        const bool command = element == PE_PanelButtonCommand;
        const bool on = option->state & State_On;
        const bool hovered = option->state & State_Enabled && option->state & State_MouseOver;
        const bool down = option->state & State_Sunken;
        if (!command && !on && !hovered && !down)
            return;
        const QColor back = option->palette.color(QPalette::Base);
        const QColor tint = on ? option->palette.color(QPalette::Accent) : option->palette.color(QPalette::Text);
        fillRounded(painter, QRectF(option->rect).adjusted(1, 1, -1, -1), 6,
                    blend(back, tint, (on ? 0.3 : 0.08) + (down ? 0.12 : hovered ? 0.06 : 0)));
        return;
    }
    case PE_IndicatorCheckBox:
    case PE_IndicatorItemViewItemCheck: {
        // Contour visible même vide ; pleine une fois cochée, un tiret si elle l'est à moitié.
        const bool on = option->state & State_On;
        const bool partly = option->state & State_NoChange;
        const QColor base = option->palette.color(QPalette::Base);
        const QColor text = option->palette.color(QPalette::Text);
        const QColor accent = option->palette.color(QPalette::Accent);
        const QPointF c = QRectF(option->rect).center();
        const QRectF box(c.x() - 6.5, c.y() - 6.5, 13, 13);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        if (!(option->state & State_Enabled))
            painter->setOpacity(0.5);
        painter->setPen(QPen(on || partly ? accent : blend(base, text, 0.5), 1.2));
        painter->setBrush(on || partly ? accent : base);
        painter->drawRoundedRect(box, 3, 3);
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(base, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (on)
            painter->drawPolyline(QPolygonF{c + QPointF(-3, 0), c + QPointF(-0.8, 2.6), c + QPointF(3.2, -2.6)});
        else if (partly)
            painter->drawLine(c + QPointF(-3, 0), c + QPointF(3, 0));
        painter->restore();
        return;
    }
    case PE_IndicatorBranch: {
        if (!(option->state & State_Children))
            return;
        const QPointF c = QRectF(option->rect).center();
        constexpr qreal s = 3.5;
        QPolygonF chevron;
        if (option->state & State_Open)
            chevron << c + QPointF(-s, -s / 2) << c + QPointF(0, s / 2) << c + QPointF(s, -s / 2);
        else
            chevron << c + QPointF(-s / 2, -s) << c + QPointF(s / 2, 0) << c + QPointF(-s / 2, s);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        QColor color = option->palette.color(QPalette::Text);
        color.setAlphaF(0.65f);
        painter->setPen(QPen(color, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->drawPolyline(chevron);
        painter->restore();
        return;
    }
    default:
        break;
    }
    QProxyStyle::drawPrimitive(element, option, painter, widget);
}

void AppStyle::drawTabClose(const QStyleOption *option, QPainter *painter, const QWidget *widget) const
{
    const bool hovered = option->state & State_Raised;    // souris sur le bouton
    const bool pressed = option->state & State_Sunken;
    const bool current = option->state & State_Selected;  // onglet courant
    if (widget && !current && !hovered && !pressed && !isTabHovered(widget))
        return;
    QColor color = option->palette.color(QPalette::WindowText);

    if (hovered || pressed) {
        QColor back = color;
        back.setAlphaF(pressed ? 0.25f : 0.14f);
        fillRounded(painter, QRectF(option->rect).adjusted(1, 1, -1, -1), 4, back);
    } else {
        // Estompée au repos, à peine visible sur les onglets d'arrière-plan.
        color.setAlphaF(current ? 0.55f : 0.3f);
    }

    const qreal half = std::min(option->rect.width(), option->rect.height()) * 0.2;
    const QPointF c = QRectF(option->rect).center();
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(color, 1.3, Qt::SolidLine, Qt::RoundCap));
    painter->drawLine(c + QPointF(-half, -half), c + QPointF(half, half));
    painter->drawLine(c + QPointF(-half, half), c + QPointF(half, -half));
    painter->restore();
}

void AppStyle::drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                           const QWidget *widget) const
{
    // En-tête de tableau à plat : fond de la vue, un filet dessous.
    if (element == CE_HeaderSection || element == CE_HeaderEmptyArea) {
        painter->fillRect(option->rect, option->palette.base());
        painter->fillRect(QRect(option->rect.left(), option->rect.bottom(), option->rect.width(), 1),
                          blend(option->palette.color(QPalette::Base), option->palette.color(QPalette::Text), 0.2));
        return;
    }
    switch (element) {
    case CE_Splitter:
        return;   // l'espace entre les panneaux suffit
    case CE_MenuItem:
        if (const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
            item && item->menuItemType != QStyleOptionMenuItem::Separator) {
            QStyleOptionMenuItem plain(*item);
            if (item->state & State_Selected && item->state & State_Enabled) {
                fillRounded(painter, item->rect, 6,
                            blend(item->palette.color(QPalette::Base), item->palette.color(QPalette::Highlight), 0.7));
                plain.state &= ~State_Selected;
            }
            QProxyStyle::drawControl(element, &plain, painter, widget);
            return;
        }
        break;
    case CE_TabBarTabShape:
        if (const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option)) {
            const bool selected = tab->state & State_Selected;
            if (selected || tab->state & State_MouseOver) {
                const QColor back = tab->palette.color(QPalette::AlternateBase);
                const QColor tint = tab->palette.color(QPalette::Highlight);
                fillRounded(painter, QRectF(tab->rect).adjusted(2, 8, -2, -8), 8, 
                            blend(back, tint, selected && !isDimmed(widget) ? 0.5 : 0.2));
            }
            return;
        }
        break;
    case CE_TabBarTabLabel:
        if (const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option)) {
            QStyleOptionTab label(*tab);
            label.state &= ~State_HasFocus;
            if (!(tab->state & State_Selected) || isDimmed(widget)) {
                const QColor text = tab->palette.color(QPalette::WindowText);
                label.palette.setColor(QPalette::WindowText,
                                       blend(tab->palette.color(QPalette::AlternateBase), text, 0.6));
            }
            QProxyStyle::drawControl(element, &label, painter, widget);
            return;
        }
        break;
    default:
        break;
    }
    QProxyStyle::drawControl(element, option, painter, widget);
}

void AppStyle::drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter,
                                  const QWidget *widget) const
{
    const auto *bar = control == CC_ScrollBar ? qstyleoption_cast<const QStyleOptionSlider *>(option) : nullptr;
    if (!bar) {
        QProxyStyle::drawComplexControl(control, option, painter, widget);
        return;
    }
    // Même fond que la vue : seule la poignée se voit.
    const QColor back = bar->palette.color(QPalette::Base);
    painter->fillRect(bar->rect, back);
    if (bar->minimum == bar->maximum)
        return;
    const bool active = bar->state & State_Enabled && bar->activeSubControls & SC_ScrollBarSlider
                        && bar->state & (State_MouseOver | State_Sunken);
    const QRectF slider = proxy()->subControlRect(CC_ScrollBar, bar, SC_ScrollBarSlider, widget);
    const qreal thickness = active ? 8 : 6;
    QRectF thumb = slider;
    if (bar->orientation == Qt::Horizontal)
        thumb = QRectF(slider.left() + 2, slider.center().y() - thickness / 2, slider.width() - 4, thickness);
    else
        thumb = QRectF(slider.center().x() - thickness / 2, slider.top() + 2, thickness, slider.height() - 4);
    fillRounded(painter, thumb, thickness / 2, blend(back, bar->palette.color(QPalette::Text), active ? 0.35 : 0.16));
}

QRect AppStyle::subControlRect(ComplexControl control, const QStyleOptionComplex *option, SubControl subControl,
                               const QWidget *widget) const
{
    const auto *bar = control == CC_ScrollBar ? qstyleoption_cast<const QStyleOptionSlider *>(option) : nullptr;
    if (!bar)
        return QProxyStyle::subControlRect(control, option, subControl, widget);

    // Sans flèches : la poignée parcourt toute la longueur.
    const bool horizontal = bar->orientation == Qt::Horizontal;
    const int length = horizontal ? bar->rect.width() : bar->rect.height();
    const qint64 range = qint64(bar->maximum) - bar->minimum;
    int size = length;
    if (range > 0) {
        size = static_cast<int>(qint64(bar->pageStep) * length / (range + bar->pageStep));
        size = std::clamp(size, std::min(ScrollBarMinimum, length), length);
    }
    const int start = sliderPositionFromValue(bar->minimum, bar->maximum, bar->sliderPosition, length - size,
                                              bar->upsideDown);
    QRect rect;
    auto span = [&](int from, int extent) {
        return horizontal ? QRect(from, 0, extent, bar->rect.height()) : QRect(0, from, bar->rect.width(), extent);
    };
    switch (subControl) {
    case SC_ScrollBarGroove:
        rect = span(0, length);
        break;
    case SC_ScrollBarSlider:
        rect = span(start, size);
        break;
    case SC_ScrollBarSubPage:
        rect = span(0, start);
        break;
    case SC_ScrollBarAddPage:
        rect = span(start + size, length - start - size);
        break;
    default:
        return {};   // flèches
    }
    return visualRect(bar->direction, bar->rect, rect.translated(bar->rect.topLeft()));
}

QRect AppStyle::subElementRect(SubElement element, const QStyleOption *option, const QWidget *widget) const
{
    QRect rect = QProxyStyle::subElementRect(element, option, widget);
    if (element == SE_LineEditContents)
        rect.adjust(6, 0, -6, 0);
    if (element == SE_TabWidgetTabBar && widget) {
        const int inset = widget->property(TabInsetProperty).toInt();
        rect.setLeft(std::max(rect.left(), inset));
        rect.setRight(std::min(rect.right() + inset, widget->width() - 1));
    }
    return rect;
}

QSize AppStyle::sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &size,
                                 const QWidget *widget) const
{
    QSize result = QProxyStyle::sizeFromContents(type, option, size, widget);
    if (type == CT_TabBarTab)
        result.setHeight(std::max(result.height(), option->fontMetrics.height() + 28));
    else if (type == CT_MenuItem) {
        const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
        if (item && item->menuItemType != QStyleOptionMenuItem::Separator)
            result += QSize(12, 6);
    } else if (type == CT_LineEdit)
        result.rheight() += 6;
    else if (type == CT_ItemViewItem && isAiry(widget))
        result.setHeight(std::max(result.height(), option->fontMetrics.height() + 10));
    return result;
}

int AppStyle::pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const
{
    if (metric == PM_ToolBarExtensionExtent)
        return 24;   // « suite » d'une barre trop étroite : 12 px chez Fusion, difficile à viser
    switch (metric) {
    case PM_ScrollBarExtent:
        return ScrollBarExtent;
    case PM_MenuHMargin:
    case PM_MenuVMargin:
        return 6;
    case PM_ScrollBarSliderMin:
        return ScrollBarMinimum;
    case PM_TabBarTabShiftVertical:
    case PM_TabBarTabShiftHorizontal:
    case PM_TabBarTabOverlap:
        return 0;
    case PM_TabBarTabHSpace:
        return 24;
    default:
        return QProxyStyle::pixelMetric(metric, option, widget);
    }
}
