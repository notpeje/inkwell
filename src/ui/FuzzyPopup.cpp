#include "ui/FuzzyPopup.h"

#include "ui/AppStyle.h"
#include "ui/FuzzyItemDelegate.h"
#include "ui/FuzzyMatcher.h"

#include <QApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMainWindow>
#include <QPainter>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int Radius = 12;

} // namespace

FuzzyPopup::FuzzyPopup(QWidget *window)
    : QWidget(window)
    , m_field(new QLineEdit(this))
    , m_list(new QListView(this))
    , m_model(new QStandardItemModel(this))
    , m_status(new QLabel(this))
{
    QFont large = m_field->font();
    large.setPointSizeF(large.pointSizeF() * 1.2);
    m_field->setFont(large);
    m_field->setFrame(false);
    m_field->setClearButtonEnabled(false);
    m_field->installEventFilter(this);
    m_list->setModel(m_model);
    m_list->setItemDelegate(new FuzzyItemDelegate(m_list));
    m_list->setFocusPolicy(Qt::NoFocus);   // le focus reste dans le champ
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setMouseTracking(true);   // survol
    m_list->setUniformItemSizes(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_status->setForegroundRole(QPalette::PlaceholderText);
    m_status->hide();

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(Shadow + 8, Shadow + 8, Shadow + 8, Shadow + 8);
    layout->setSpacing(13);   // le trait sous le champ est au milieu
    layout->addWidget(m_field);
    layout->addWidget(m_list);
    layout->addWidget(m_status);

    connect(m_field, &QLineEdit::textChanged, this, &FuzzyPopup::refilter);
    connect(m_list, &QListView::clicked, this, [this](const QModelIndex &index) {
        m_list->setCurrentIndex(index);
        acceptCurrent();
    });
    // Le focus part ailleurs (clic dans l'éditeur, l'arbre…) : la popup se ferme.
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) {
        if (isOpen() && now && now != this && !isAncestorOf(now)) {
            m_previousFocus = nullptr;
            hide();
        }
    });
    if (window)
        window->installEventFilter(this);   // suivre la taille de la fenêtre
    applyColors();
    hide();
}

FuzzyPopup::~FuzzyPopup()
{
    // Le champ perd le focus quand QWidget détruit ses enfants : cet objet n'existe déjà plus.
    disconnect(qApp, nullptr, this, nullptr);
}

void FuzzyPopup::applyColors()
{
    // Un peu plus clair (thème sombre) que les panneaux : la fenêtre est au-dessus d'eux.
    const QPalette app = QApplication::palette();
    QPalette palette = app;
    const bool dark = app.color(QPalette::Base).lightness() < 128;
    palette.setColor(QPalette::Base, dark ? AppStyle::blend(app.color(QPalette::Base), app.color(QPalette::Text), 0.05)
                                          : app.color(QPalette::Base));
    m_coloring = true;
    setPalette(palette);
    m_coloring = false;
}

void FuzzyPopup::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    const bool paletteChanged =
        event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange;
    if (paletteChanged && !m_coloring)
        applyColors();   // thème changé
}

void FuzzyPopup::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF box = QRectF(rect()).adjusted(Shadow, Shadow, -Shadow, -Shadow);
    // Ombre : rectangles de plus en plus petits, très transparents, qui s'additionnent.
    painter.setPen(Qt::NoPen);
    const bool dark = palette().color(QPalette::Base).lightness() < 128;
    painter.setBrush(QColor(0, 0, 0, dark ? 9 : 4));
    for (int grow = Shadow - 2; grow > 0; grow -= 2)
        painter.drawRoundedRect(box.adjusted(-grow, 2 - grow, grow, 2 + grow), Radius + grow, Radius + grow);
    const QColor back = palette().color(QPalette::Base);
    const QColor line = AppStyle::blend(back, palette().color(QPalette::Text), 0.14);
    painter.setPen(line);
    painter.setBrush(back);
    painter.drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), Radius, Radius);
    if (m_list->isVisible() || m_status->isVisible()) {
        const qreal y = m_field->geometry().bottom() + layout()->spacing() / 2 + 0.5;
        painter.drawLine(QPointF(box.left() + 1, y), QPointF(box.right() - 1, y));
    }
}

void FuzzyPopup::popup()
{
    QWidget *focus = QApplication::focusWidget();
    if (!isOpen())
        m_previousFocus = focus && focus != m_field ? focus : nullptr;
    m_field->blockSignals(true);
    m_field->clear();
    m_field->blockSignals(false);
    refilter();
    show();
    raise();
    m_field->setFocus(Qt::PopupFocusReason);
}

void FuzzyPopup::dismiss()
{
    const QPointer<QWidget> previous = m_previousFocus;
    m_previousFocus = nullptr;
    hide();
    if (previous)
        previous->setFocus(Qt::PopupFocusReason);
}

int FuzzyPopup::rowCount() const
{
    return m_model->rowCount();
}

int FuzzyPopup::currentItem() const
{
    const QModelIndex index = m_list->currentIndex();
    return index.isValid() ? index.data(FuzzyItemDelegate::ItemRole).toInt() : -1;
}

QString FuzzyPopup::rowText(int row) const
{
    return m_model->index(row, 0).data(Qt::DisplayRole).toString();
}

void FuzzyPopup::setStatus(const QString &text)
{
    m_status->setText(text);
    m_status->setVisible(!text.isEmpty());
    if (isOpen())
        place();
}

QString FuzzyPopup::status() const
{
    return m_status->text();
}

void FuzzyPopup::acceptCurrent()
{
    const int item = currentItem();
    if (item < 0)
        return;
    dismiss();
    accept(item);
}

void FuzzyPopup::setItems(const QList<Item> &items)
{
    m_items = items;
    refilter();
}

QList<FuzzyPopup::Row> FuzzyPopup::filter(const QString &query) const
{
    QList<Row> rows;
    const FuzzyMatcher matcher(query);
    if (matcher.isEmpty()) {
        for (int i = 0; i < m_items.size() && i < MaxRows; ++i)
            rows << Row{i, 0.0, {}, {}};
        return rows;
    }
    for (int i = 0; i < m_items.size(); ++i) {
        const std::optional<double> text = matcher.score(m_items.at(i).text);
        const std::optional<double> detail = matcher.score(m_items.at(i).detail);
        if (text || detail)
            rows << Row{i, std::max(text.value_or(-1e9), detail.value_or(-1e9)), {}, {}};
    }
    keepBest(&rows);
    for (Row &row : rows) {
        row.textMatches = matcher.positions(m_items.at(row.item).text);
        row.detailMatches = matcher.positions(m_items.at(row.item).detail);
    }
    return rows;
}

void FuzzyPopup::keepBest(QList<Row> *rows) const
{
    auto better = [this](const Row &a, const Row &b) {
        if (a.score != b.score)
            return a.score > b.score;
        const Item &ia = m_items.at(a.item);
        const Item &ib = m_items.at(b.item);
        const qsizetype la = ia.text.size() + ia.detail.size();
        const qsizetype lb = ib.text.size() + ib.detail.size();
        if (la != lb)
            return la < lb;
        return a.item < b.item;
    };
    const qsizetype keep = std::min<qsizetype>(rows->size(), MaxRows);
    std::partial_sort(rows->begin(), rows->begin() + keep, rows->end(), better);
    rows->resize(keep);
}

void FuzzyPopup::refilter()
{
    const QList<Row> rows = filter(m_field->text());
    m_model->clear();
    for (const Row &row : rows) {
        const Item &item = m_items.at(row.item);
        auto *it = new QStandardItem(item.text);   // propriété : le modèle (appendRow)
        it->setData(item.detail, FuzzyItemDelegate::DetailRole);
        it->setData(item.shortcut, FuzzyItemDelegate::ShortcutRole);
        it->setData(QVariant::fromValue(row.textMatches), FuzzyItemDelegate::TextMatchesRole);
        it->setData(QVariant::fromValue(row.detailMatches), FuzzyItemDelegate::DetailMatchesRole);
        it->setData(row.item, FuzzyItemDelegate::ItemRole);
        m_model->appendRow(it);
    }
    if (m_model->rowCount() > 0)
        m_list->setCurrentIndex(m_model->index(0, 0));
    if (isOpen())
        place();
}

void FuzzyPopup::moveSelection(int delta, bool wrap)
{
    const int count = m_model->rowCount();
    if (count == 0)
        return;
    const int current = m_list->currentIndex().isValid() ? m_list->currentIndex().row() : 0;
    int row = current + delta;
    if (wrap)
        row = (row % count + count) % count;
    else
        row = std::clamp(row, 0, count - 1);
    m_list->setCurrentIndex(m_model->index(row, 0));
}

void FuzzyPopup::place()
{
    QWidget *window = parentWidget();
    if (!window)
        return;
    // Liste : autant de lignes que de résultats, au plus VisibleRows.
    const int rows = std::min(m_model->rowCount(), VisibleRows);
    m_list->setVisible(rows > 0);
    const int rowHeight = rows > 0 ? std::max(m_list->sizeHintForRow(0), 1) : 0;
    m_list->setFixedHeight(rows * rowHeight + 2 * m_list->frameWidth());

    const int width = std::clamp(window->width() / 2, std::min(420, window->width() - 20), 760) + 2 * Shadow;
    int top = 0;
    if (auto *main = qobject_cast<QMainWindow *>(window); main && main->centralWidget())
        top = main->centralWidget()->y();
    layout()->activate();
    const int height = layout()->sizeHint().height();
    setGeometry((window->width() - width) / 2, top + 34 - Shadow, width, height);
}

void FuzzyPopup::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    place();
}

bool FuzzyPopup::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize && isOpen()) {
        place();
        return false;
    }
    if (watched != m_field)
        return QWidget::eventFilter(watched, event);

    const auto type = event->type();
    if (type != QEvent::ShortcutOverride && type != QEvent::KeyPress)
        return false;
    auto *key = static_cast<QKeyEvent *>(event);
    if (key->modifiers() & ~Qt::KeypadModifier)
        return false;
    switch (key->key()) {
    case Qt::Key_Escape:
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
    case Qt::Key_Return:
    case Qt::Key_Enter:
        break;
    default:
        return false;
    }
    // Ces touches sont pour la popup, pas pour les raccourcis de la fenêtre (échap…).
    if (type == QEvent::ShortcutOverride) {
        event->accept();
        return true;
    }
    switch (key->key()) {
    case Qt::Key_Escape:
        dismiss();
        break;
    case Qt::Key_Up:
        moveSelection(-1, true);
        break;
    case Qt::Key_Down:
        moveSelection(1, true);
        break;
    case Qt::Key_PageUp:
        moveSelection(-VisibleRows, false);
        break;
    case Qt::Key_PageDown:
        moveSelection(VisibleRows, false);
        break;
    default:
        acceptCurrent();
        break;
    }
    return true;
}
