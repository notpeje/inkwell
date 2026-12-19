#include "notebook/TodoFilterBar.h"

#include "editor/Theme.h"
#include "ui/AppStyle.h"

#include <QCalendarWidget>
#include <QDateEdit>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QToolButton>
#include <QWidgetAction>

namespace {

const QDate NoDate(2000, 1, 1);   // minimum des champs de date, affiché « — » : pas de borne
const char *const DateFormat = "dd/MM/yyyy";

QString hex(const QColor &color)
{
    return color.name(QColor::HexRgb);
}

} // namespace

TodoFilterBar::TodoFilterBar(QWidget *parent)
    : QWidget(parent)
    , m_chipLayout(new QHBoxLayout)
    , m_period(new QToolButton(this))
    , m_clear(new QToolButton(this))
{
    m_chipLayout->setContentsMargins(0, 0, 0, 0);
    m_chipLayout->setSpacing(6);

    m_period->setPopupMode(QToolButton::InstantPopup);
    m_period->setAutoRaise(true);
    m_period->setFocusPolicy(Qt::NoFocus);
    m_period->setCursor(Qt::PointingHandCursor);
    m_period->setToolTip(tr("Tâches en cours pendant une période"));
    buildPeriodMenu();

    m_clear->setText(tr("Effacer les filtres"));
    m_clear->setAutoRaise(true);
    m_clear->setFocusPolicy(Qt::NoFocus);
    m_clear->setCursor(Qt::PointingHandCursor);
    m_clear->hide();
    connect(m_clear, &QToolButton::clicked, this, &TodoFilterBar::clearRequested);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    layout->addLayout(m_chipLayout);
    layout->addStretch(1);
    layout->addWidget(m_period);
    layout->addWidget(m_clear);
    updatePeriod();
}

void TodoFilterBar::buildPeriodMenu()
{
    auto *menu = new QMenu(m_period);
    auto *panel = new QWidget(menu);
    auto *grid = new QGridLayout(panel);
    grid->setContentsMargins(12, 10, 12, 10);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(8);
    const auto dateEdit = [this, panel] {
        auto *edit = new QDateEdit(panel);
        edit->setDisplayFormat(QLatin1String(DateFormat));
        edit->setCalendarPopup(true);
        edit->setMinimumDate(NoDate);
        edit->setSpecialValueText(QStringLiteral("—"));
        edit->setDate(NoDate);
        edit->calendarWidget()->installEventFilter(this);
        connect(edit, &QDateEdit::dateChanged, this, [this] {
            if (m_updating)
                return;
            const auto read = [](const QDateEdit *e) { return e->date() == NoDate ? QDate() : e->date(); };
            setPeriod(read(m_fromEdit), read(m_toEdit));
        });
        return edit;
    };
    m_fromEdit = dateEdit();
    m_toEdit = dateEdit();
    grid->addWidget(new QLabel(tr("Du"), panel), 0, 0);
    grid->addWidget(m_fromEdit, 0, 1);
    grid->addWidget(new QLabel(tr("au"), panel), 0, 2);
    grid->addWidget(m_toEdit, 0, 3);
    auto *shortcuts = new QHBoxLayout;
    shortcuts->setSpacing(6);
    const auto shortcut = [this, panel, shortcuts](const QString &text, std::function<void(const QDate &)> set) {
        auto *button = new QPushButton(text, panel);
        button->setFocusPolicy(Qt::NoFocus);
        connect(button, &QPushButton::clicked, this, [set = std::move(set)] { set(QDate::currentDate()); });
        shortcuts->addWidget(button);
    };
    for (const auto &[text, which] : {std::pair{tr("Cette semaine"), Preset::Week},
                                      std::pair{tr("Ce mois"), Preset::Month},
                                      std::pair{tr("Cette année"), Preset::Year}})
        shortcut(text, [this, which](const QDate &) { applyPreset(which); });
    shortcut(tr("Toutes"), [this](const QDate &) { setPeriod({}, {}); });
    grid->addLayout(shortcuts, 1, 0, 1, 4);
    auto *action = new QWidgetAction(menu);
    action->setDefaultWidget(panel);
    menu->addAction(action);
    m_period->setMenu(menu);
}

bool TodoFilterBar::eventFilter(QObject *watched, QEvent *event)
{
    // Calendrier d'un champ vide : ouvert sur le mois courant, pas sur janvier 2000.
    if (event->type() == QEvent::Show)
        if (auto *calendar = qobject_cast<QCalendarWidget *>(watched); calendar && calendar->selectedDate() == NoDate)
            calendar->setCurrentPage(QDate::currentDate().year(), QDate::currentDate().month());
    return QWidget::eventFilter(watched, event);
}

void TodoFilterBar::setTheme(const Theme &theme, TagColor color)
{
    m_color = std::move(color);
    m_base = theme.background;
    m_text = theme.foreground;
    m_dim = theme.comment;
    m_accent = theme.accent();
    QPalette dim = palette();
    for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::ButtonText})
        dim.setColor(role, theme.comment);
    m_period->setPalette(dim);
    m_clear->setPalette(dim);
    styleChips();
}

QString TodoFilterBar::periodText(const QDate &from, const QDate &to)
{
    const QString format = QLatin1String(DateFormat);
    if (from.isValid() && to.isValid())
        return from == to ? from.toString(format) : QStringLiteral("%1 → %2").arg(from.toString(format), to.toString(format));
    if (from.isValid())
        return tr("depuis le %1").arg(from.toString(format));
    if (to.isValid())
        return tr("jusqu'au %1").arg(to.toString(format));
    return tr("Dates : toutes");
}

std::pair<QDate, QDate> TodoFilterBar::preset(Preset preset, const QDate &today)
{
    switch (preset) {
    case Preset::Week: {
        const QDate monday = today.addDays(1 - today.dayOfWeek());   // dayOfWeek : lundi = 1
        return {monday, monday.addDays(6)};
    }
    case Preset::Month:
        return {QDate(today.year(), today.month(), 1), QDate(today.year(), today.month(), today.daysInMonth())};
    case Preset::Year:
        return {QDate(today.year(), 1, 1), QDate(today.year(), 12, 31)};
    }
    return {};
}

void TodoFilterBar::setTags(const QStringList &tags, bool untagged)
{
    const bool untaggedShown = untagged && !tags.isEmpty();   // « sans tag » n'a de sens qu'à côté d'autres
    if (tags == m_tags && untaggedShown == m_untagged)
        return;
    m_tags = tags;
    m_untagged = untaggedShown;
    rebuildChips();
    // Tag allumé disparu : filtre retiré.
    if (m_byTag && (m_tag.isEmpty() ? !m_untagged : !m_tags.contains(m_tag, Qt::CaseInsensitive)))
        setTagFilter(false);
}

QToolButton *TodoFilterBar::chipFor(const QString &tag, bool untagged)
{
    auto *chip = new QToolButton(this);
    chip->setText(untagged ? tr("sans tag") : tag);
    chip->setCheckable(true);
    chip->setFocusPolicy(Qt::NoFocus);
    chip->setCursor(Qt::PointingHandCursor);
    chip->setProperty("tag", untagged ? QString() : tag);
    chip->setToolTip(untagged ? tr("Seulement les tâches sans tag") : tr("Seulement les tâches « %1 »").arg(tag));
    connect(chip, &QToolButton::clicked, this, [this, chip](bool checked) {
        setTagFilter(checked, chip->property("tag").toString());
    });
    return chip;
}

void TodoFilterBar::rebuildChips()
{
    qDeleteAll(m_chips);
    m_chips.clear();
    for (const QString &tag : m_tags)
        m_chips << chipFor(tag, false);
    if (m_untagged)
        m_chips << chipFor({}, true);
    for (QToolButton *chip : m_chips)
        m_chipLayout->addWidget(chip);
    styleChips();
}

void TodoFilterBar::styleChips()
{
    if (!m_base.isValid())
        return;
    for (QToolButton *chip : m_chips) {
        const QString tag = chip->property("tag").toString();
        const QColor color = tag.isEmpty() || !m_color ? m_dim : m_color(tag);
        const bool on = m_byTag && tag.compare(m_tag, Qt::CaseInsensitive) == 0;
        {
            const QSignalBlocker block(chip);
            chip->setChecked(on);
        }
        chip->setStyleSheet(QStringLiteral(
            "QToolButton { border: 1px solid %1; border-radius: 10px; padding: 2px 10px; background: %2;"
            " color: %3; font-weight: 600; }"
            "QToolButton:hover { background: %4; }"
            "QToolButton:checked { background: %5; color: %6; border-color: %5; }")
                                .arg(hex(AppStyle::blend(m_base, color, 0.35)), hex(AppStyle::blend(m_base, color, 0.12)),
                                     hex(AppStyle::blend(color, m_text, 0.15)), hex(AppStyle::blend(m_base, color, 0.25)),
                                     hex(color), hex(m_base)));
    }
}

void TodoFilterBar::setTagFilter(bool byTag, const QString &tag)
{
    const QString wanted = byTag ? tag : QString();
    if (byTag == m_byTag && wanted == m_tag)
        return;
    m_byTag = byTag;
    m_tag = wanted;
    styleChips();   // un seul allumé
    Q_EMIT changed();
}

void TodoFilterBar::setPeriod(const QDate &from, const QDate &to)
{
    // Bornes à l'envers : remises dans l'ordre.
    QDate a = from, b = to;
    if (a.isValid() && b.isValid() && a > b)
        std::swap(a, b);
    if (a == m_from && b == m_to)
        return;
    m_from = a;
    m_to = b;
    updatePeriod();
    Q_EMIT changed();
}

void TodoFilterBar::updatePeriod()
{
    m_period->setText(periodText(m_from, m_to));
    // Graisse seule : la police reste celle de la page (posée après la création de la barre).
    m_period->setStyleSheet(m_from.isValid() || m_to.isValid() ? QStringLiteral("QToolButton { font-weight: 600; }")
                                                              : QString());
    const QScopedValueRollback<bool> guard(m_updating, true);
    m_fromEdit->setDate(m_from.isValid() ? m_from : NoDate);
    m_toEdit->setDate(m_to.isValid() ? m_to : NoDate);
}

void TodoFilterBar::clear()
{
    const bool was = isActive();
    {
        const QSignalBlocker block(this);
        setTagFilter(false);
        setPeriod({}, {});
    }
    if (was)
        Q_EMIT changed();
}

void TodoFilterBar::setClearShown(bool shown)
{
    m_clear->setVisible(shown);
}
