#include "ui/AppColorMenu.h"

#include <QPainter>

namespace {

// Pastille ronde ; cerclée, pour se voir sur un menu de la même couleur ; cochée : un point.
QIcon swatch(const QColor &color, const QColor &ring, bool checked, qreal ratio)
{
    QPixmap pixmap(QSize(16, 16) * ratio);
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(ring, checked ? 1.8 : 1.0));
    painter.setBrush(color);
    painter.drawEllipse(QRectF(1.5, 1.5, 13, 13));
    if (checked) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(color.lightness() < 128 ? Qt::white : Qt::black);
        painter.drawEllipse(QRectF(5.5, 5.5, 5, 5));
    }
    return QIcon(pixmap);
}

} // namespace

AppColorMenu::AppColorMenu(AppColor::App app, const QString &current, QWidget *parent)
    : QMenu(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);
    const QString original = AppColor::original(app);
    addColor(tr("Couleur d'origine"), original, current);
    addSeparator();
    bool known = current == original;
    bool dark = true;
    for (const AppColor::Preset &preset : AppColor::presets()) {
        const bool isDark = AppColor::color(preset.value).lightness() < 128;
        if (dark && !isDark)
            addSeparator();
        dark = isDark;
        addColor(preset.name, preset.value, current);
        known = known || preset.value == current;
    }
    addSeparator();
    if (!known)   // couleur libre, ou thème choisi dans config.json
        addColor(tr("Actuelle (%1)").arg(current), current, current);
    connect(addAction(tr("Autre couleur…")), &QAction::triggered, this, &AppColorMenu::customRequested);
}

void AppColorMenu::addColor(const QString &name, const QString &value, const QString &current)
{
    // Pas d'action cochable : la coche prendrait la place de la pastille.
    const bool checked = value == current;
    QAction *action = addAction(swatch(AppColor::color(value), palette().color(QPalette::WindowText), checked,
                                       devicePixelRatioF()), name);
    action->setData(value);
    action->setIconVisibleInMenu(true);
    if (checked) {
        QFont font = action->font();
        font.setBold(true);
        action->setFont(font);
    }
    connect(action, &QAction::triggered, this, [this, value, checked] {
        if (!checked)
            Q_EMIT colorChosen(value);
    });
}
