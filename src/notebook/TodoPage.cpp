#include "notebook/TodoPage.h"

#include "editor/Theme.h"
#include "notebook/TodoDelegate.h"
#include "notebook/TodoEditor.h"
#include "notebook/TodoFilterBar.h"
#include "notebook/TodoList.h"
#include "ui/AppStyle.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QInputDialog>
#include <QMenu>
#include <QRegularExpressionValidator>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>
#include <tuple>

namespace {

constexpr int IdRole = TodoDelegate::IdRole;
constexpr int MaxWidth = 960;   // au-delà, les lignes deviennent difficiles à suivre

} // namespace

namespace {

// Loupe fine, à la couleur du texte estompé (pas d'icône du bureau, souvent criarde).
QIcon magnifier(const QColor &ink)
{
    const qreal ratio = qApp->devicePixelRatio();
    QPixmap pixmap(QSize(16, 16) * ratio);
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap));
    p.drawEllipse(QRectF(2.5, 2.5, 8, 8));
    p.drawLine(QPointF(9.6, 9.6), QPointF(13.5, 13.5));
    return QIcon(pixmap);
}

} // namespace

TodoPage::TodoPage(QWidget *parent)
    : QWidget(parent)
    , m_list(new TodoList(this))
    , m_delegate(new TodoDelegate(this))
    , m_title(new QLabel(tr("Tâches"), this))
    , m_summary(new QLabel(this))
    , m_field(new QLineEdit(this))
    , m_tagField(new QLineEdit(this))
    , m_search(new QLineEdit(this))
    , m_filterBar(new TodoFilterBar(this))
    , m_scroll(new QScrollArea(this))
    , m_pending(new QListWidget(this))
    , m_doneToggle(new QToolButton(this))
    , m_done(new QListWidget(this))
{
    // Posée sur l'éditeur : ni son rôle de fond ni sa police de code, ceux de l'interface.
    setAutoFillBackground(true);
    setBackgroundRole(QPalette::Window);
    QFont base = QApplication::font();
    base.setPointSizeF(base.pointSizeF() + 1);
    setFont(base);
    QFont title = base;
    title.setPointSizeF(base.pointSizeF() * 1.9);
    title.setWeight(QFont::DemiBold);
    m_title->setFont(title);

    m_field->setPlaceholderText(tr("Ajouter une tâche, entrée pour valider"));
    m_field->setClearButtonEnabled(true);
    m_field->setMinimumHeight(m_field->sizeHint().height() + 12);
    m_field->setTextMargins(6, 0, 6, 0);
    setFocusProxy(m_field);

    // Tag de la tâche à ajouter : court, sans espaces.
    m_tagField->setPlaceholderText(tr("tag"));
    m_tagField->setMaxLength(TodoList::TagLength);
    m_tagField->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\S*")), m_tagField));
    m_tagField->setAlignment(Qt::AlignCenter);
    m_tagField->setFixedWidth(QFontMetrics(font()).horizontalAdvance(QStringLiteral("MMMMMM")) + 20);
    m_tagField->setMinimumHeight(m_field->minimumHeight());
    m_tagField->setToolTip(tr("Tag de la tâche, %1 caractères au plus").arg(TodoList::TagLength));
    m_tagField->installEventFilter(this);
    connect(m_tagField, &QLineEdit::returnPressed, this, [this] {
        if (m_field->text().trimmed().isEmpty())
            m_field->setFocus();
        else
            addTask();
    });
    setTabOrder(m_tagField, m_field);

    m_search->setPlaceholderText(tr("Rechercher une tâche"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(260);
    m_search->setMinimumHeight(m_field->minimumHeight());
    m_search->setTextMargins(2, 0, 4, 0);
    m_searchIcon = m_search->addAction(QIcon(), QLineEdit::LeadingPosition);
    m_search->setToolTip(tr("Rechercher dans le texte des tâches (ctrl-f) ; échap efface"));
    m_search->installEventFilter(this);
    connect(m_search, &QLineEdit::textChanged, this, &TodoPage::rebuild);
    connect(m_filterBar, &TodoFilterBar::changed, this, &TodoPage::rebuild);
    connect(m_filterBar, &TodoFilterBar::clearRequested, this, [this] {
        m_filterBar->clear();
        m_search->clear();
        rebuild();
    });

    for (QListWidget *view : {m_pending, m_done}) {
        view->setItemDelegate(m_delegate);
        view->setFrameShape(QFrame::NoFrame);
        view->setSelectionMode(QAbstractItemView::ExtendedSelection);
        view->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
        view->setUniformItemSizes(true);
        view->setMouseTracking(true);
        view->viewport()->setAttribute(Qt::WA_Hover);
        // Hauteur ajustée au contenu : c'est la page entière qui défile.
        view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        view->setContextMenuPolicy(Qt::CustomContextMenu);
        view->installEventFilter(this);
        connect(view, &QListWidget::itemChanged, this, &TodoPage::itemChanged);
        connect(view, &QWidget::customContextMenuRequested, this, [this, view](const QPoint &pos) {
            QMenu menu(this);
            if (!view->selectedItems().isEmpty()) {
                connect(menu.addAction(tr("Modifier")), &QAction::triggered, this,
                        [view] { view->editItem(view->currentItem()); });
                const QString id = view->currentItem() ? view->currentItem()->data(IdRole).toString() : QString();
                connect(menu.addAction(tr("Changer le tag…")), &QAction::triggered, this, [this, id] { askTag(id); });
                connect(menu.addAction(tr("Supprimer")), &QAction::triggered, this, &TodoPage::deleteSelected);
            }
            if (view == m_done)
                connect(menu.addAction(tr("Supprimer toutes les tâches faites")), &QAction::triggered,
                        m_list, &TodoList::removeDone);
            if (!menu.isEmpty())
                menu.exec(view->viewport()->mapToGlobal(pos));
        });
    }
    // Crayon et corbeille de la ligne.
    connect(m_delegate, &TodoDelegate::editRequested, this, [this](const QModelIndex &index) {
        for (QListWidget *view : {m_pending, m_done})
            if (index.model() == view->model()) {
                view->setCurrentIndex(index);
                view->edit(index);
            }
    });
    connect(m_delegate, &TodoDelegate::taskEdited, this, [this](const QString &id, const QString &text, const QString &tag) {
        QMetaObject::invokeMethod(this, [this, id, text, tag] { m_list->update(m_list->indexOf(id), text, tag); },
                                  Qt::QueuedConnection);
    });
    connect(m_delegate, &TodoDelegate::tagRequested, this, [this](const QModelIndex &index) {
        const QString id = index.data(TodoDelegate::IdRole).toString();
        QMetaObject::invokeMethod(this, [this, id] { askTag(id); }, Qt::QueuedConnection);
    });
    connect(m_delegate, &TodoDelegate::deleteRequested, this, [this](const QModelIndex &index) {
        const QString id = index.data(TodoDelegate::IdRole).toString();
        QMetaObject::invokeMethod(this, [this, id] { m_list->remove({id}); }, Qt::QueuedConnection);
    });
    // Glisser pour réordonner : seulement parmi les tâches à faire.
    m_pending->setDragDropMode(QAbstractItemView::InternalMove);
    m_pending->setDefaultDropAction(Qt::MoveAction);
    QAbstractItemModel *model = m_pending->model();
    connect(model, &QAbstractItemModel::rowsMoved, this, &TodoPage::syncOrder);
    connect(model, &QAbstractItemModel::rowsInserted, this, &TodoPage::syncOrder);
    connect(model, &QAbstractItemModel::rowsRemoved, this, &TodoPage::syncOrder);
    m_done->setDragDropMode(QAbstractItemView::NoDragDrop);

    m_doneToggle->setCheckable(true);
    m_doneToggle->setChecked(false);   // faites repliées
    m_doneToggle->setAutoRaise(true);
    m_doneToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_doneToggle->setFocusPolicy(Qt::NoFocus);
    m_doneToggle->setCursor(Qt::PointingHandCursor);
    connect(m_doneToggle, &QToolButton::toggled, this, [this] { updateDoneToggle(); });

    m_field->installEventFilter(this);
    connect(m_field, &QLineEdit::returnPressed, this, &TodoPage::addTask);

    // En-tête fixe : titre et décompte, champ d'ajout.
    // Titre et décompte à gauche, recherche à droite, centrée sur eux.
    auto *heading = new QVBoxLayout;
    heading->setSpacing(2);
    heading->addWidget(m_title);
    heading->addWidget(m_summary);
    auto *header = new QHBoxLayout;
    header->setSpacing(16);
    header->addLayout(heading);
    header->addStretch(1);
    header->addWidget(m_search, 0, Qt::AlignVCenter);

    // Listes dans une seule zone qui défile, faites juste sous les tâches à faire.
    auto *content = new QWidget;
    content->setAutoFillBackground(false);
    auto *lists = new QVBoxLayout(content);
    lists->setContentsMargins(0, 0, 0, 0);
    lists->setSpacing(0);
    lists->addWidget(m_pending);
    lists->addSpacing(14);
    lists->addWidget(m_doneToggle, 0, Qt::AlignLeft);
    lists->addSpacing(4);
    lists->addWidget(m_done);
    lists->addStretch(1);
    m_scroll->setWidget(content);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setAutoFillBackground(false);

    auto *column = new QWidget(this);
    column->setMaximumWidth(MaxWidth);
    auto *layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 28, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(header);
    layout->addSpacing(14);
    auto *entry = new QHBoxLayout;
    entry->setSpacing(8);
    entry->addWidget(m_tagField);
    entry->addWidget(m_field, 1);
    layout->addLayout(entry);
    layout->addSpacing(12);
    layout->addWidget(m_filterBar);
    layout->addSpacing(10);
    layout->addWidget(m_scroll, 1);
    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(32, 0, 32, 0);
    outer->addStretch(1);
    outer->addWidget(column, 100);
    outer->addStretch(1);

    connect(m_list, &TodoList::changed, this, &TodoPage::rebuild);
    rebuild();
}

void TodoPage::setTheme(const Theme &theme)
{
    QPalette p = palette();
    for (const QPalette::ColorRole role : {QPalette::Window, QPalette::Base, QPalette::Button})
        p.setColor(role, theme.background);
    p.setColor(QPalette::AlternateBase, theme.currentLine);
    for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText,
                                           QPalette::HighlightedText})
        p.setColor(role, theme.foreground);
    p.setColor(QPalette::Highlight, theme.selection);
    p.setColor(QPalette::PlaceholderText, theme.comment);
    setPalette(p);
    // Champ un peu détaché du fond.
    QPalette field = p;
    field.setColor(QPalette::Base, AppStyle::blend(theme.background, theme.foreground, theme.isDark ? 0.06 : 0.03));
    m_field->setPalette(field);
    m_search->setPalette(field);
    m_tagField->setPalette(field);
    // Couleurs vives du terminal du thème (rouge, vert, jaune, bleu, magenta, cyan).
    m_delegate->setTagColors({theme.ansi[9], theme.ansi[10], theme.ansi[11], theme.ansi[12], theme.ansi[13],
                              theme.ansi[14]});
    m_searchIcon->setIcon(magnifier(theme.comment));
    m_filterBar->setTheme(theme, [this](const QString &tag) { return m_delegate->tagColor(tag); });
    m_delegate->setColors(theme.accent(), theme.comment);
    QPalette dim = p;
    for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::ButtonText})
        dim.setColor(role, theme.comment);
    m_summary->setPalette(dim);
    m_doneToggle->setPalette(dim);
    rebuild();
}

QListWidget *TodoPage::activeView() const
{
    return m_done->hasFocus() ? m_done : m_pending;
}

QLineEdit *TodoPage::focusedLineEdit() const
{
    auto *edit = qobject_cast<QLineEdit *>(QApplication::focusWidget());
    return edit && isAncestorOf(edit) ? edit : nullptr;
}

QStringList TodoPage::selectedIds() const
{
    const QListWidget *view = activeView();
    QStringList ids;
    for (int row = 0; row < view->count(); ++row)
        if (view->item(row)->isSelected())
            ids << view->item(row)->data(IdRole).toString();
    return ids;
}

TodoList::Filter TodoPage::filter() const
{
    TodoList::Filter f;
    f.text = m_search->text();
    f.byTag = m_filterBar->byTag();
    f.tag = m_filterBar->tag();
    f.from = m_filterBar->from();
    f.to = m_filterBar->to();
    return f;
}

void TodoPage::rebuild()
{
    {
        // Pastilles des tags présents ; un tag allumé disparu s'éteint, sans rappel ici.
        const QSignalBlocker block(m_filterBar);
        m_filterBar->setTags(m_list->tags(), m_list->hasUntagged());
    }
    m_filterBar->setVisible(m_list->count() > 0);
    const auto state = [](const QListWidget *view) {
        QSet<QString> selected;
        for (const QListWidgetItem *item : view->selectedItems())
            selected << item->data(IdRole).toString();
        const QString current = view->currentItem() ? view->currentItem()->data(IdRole).toString() : QString();
        return std::make_tuple(selected, current, view->verticalScrollBar()->value());
    };
    const auto pendingState = state(m_pending);
    const auto doneState = state(m_done);

    int column = 0;
    for (int i = 0; i < m_list->count(); ++i)
        column = std::max(column, TodoDelegate::tagWidth(m_pending->font(), m_list->tag(i)));
    m_delegate->setTagColumn(column);
    m_rebuilding = true;
    fill(m_pending, 0, m_list->pendingCount());
    fill(m_done, m_list->pendingCount(), m_list->count());
    m_rebuilding = false;

    const auto restore = [](QListWidget *view, const auto &saved) {
        const auto &[selected, current, scroll] = saved;
        for (int row = 0; row < view->count(); ++row) {
            QListWidgetItem *item = view->item(row);
            const QString id = item->data(IdRole).toString();
            if (id == current)
                view->setCurrentItem(item, QItemSelectionModel::NoUpdate);
            item->setSelected(selected.contains(id));
        }
        view->verticalScrollBar()->setValue(scroll);
    };
    restore(m_pending, pendingState);
    restore(m_done, doneState);

    const int pending = m_list->pendingCount();
    const int done = m_list->count() - pending;
    const auto shown = [](const QListWidget *view) {
        int n = 0;
        for (int row = 0; row < view->count(); ++row)
            n += view->item(row)->isHidden() ? 0 : 1;
        return n;
    };
    QString summary;
    const bool filtered = filter().isActive();
    m_filterBar->setClearShown(filtered);
    if (!filtered) {
        summary = pending == 0 ? tr("Rien à faire") : tr("%n à faire", nullptr, pending);
        if (done > 0)
            summary += QStringLiteral("  ·  ") + tr("%n faite(s)", nullptr, done);
    } else {
        const int found = shown(m_pending) + shown(m_done);
        summary = found == 0 ? tr("Aucune tâche trouvée") : tr("%n tâche(s) trouvée(s)", nullptr, found);
    }
    m_summary->setText(summary);
    m_pending->setVisible(shown(m_pending) > 0);
    updateDoneToggle();
}

void TodoPage::fill(QListWidget *view, int from, int to)
{
    const bool done = view == m_done;
    const TodoList::Filter current = filter();
    view->clear();
    for (int i = from; i < to; ++i) {
        auto *item = new QListWidgetItem(m_list->text(i), view);   // à la liste
        item->setData(TodoDelegate::IdRole, m_list->id(i));
        item->setData(TodoDelegate::CreatedRole, m_list->created(i));
        item->setData(TodoDelegate::DoneAtRole, m_list->doneAt(i));
        item->setData(TodoDelegate::TagRole, m_list->tag(i));
        Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable | Qt::ItemIsEditable;
        if (!done)
            flags |= Qt::ItemIsDragEnabled;
        item->setFlags(flags);
        item->setCheckState(done ? Qt::Checked : Qt::Unchecked);
        item->setHidden(!m_list->accepts(i, current));
    }
    // Toute la liste visible : la zone qui défile est la page.
    int height = 0;
    for (int row = 0; row < view->count(); ++row)
        if (!view->item(row)->isHidden())
            height += view->sizeHintForRow(row);
    view->setFixedHeight(height);
}

void TodoPage::updateDoneToggle()
{
    // Pendant une recherche : faites trouvées montrées, même repliées.
    const bool searching = filter().isActive();
    int done = 0;
    for (int row = 0; row < m_done->count(); ++row)
        done += m_done->item(row)->isHidden() ? 0 : 1;
    const bool open = m_doneToggle->isChecked() || searching;
    m_doneToggle->setVisible(done > 0);
    m_doneToggle->setText(tr("Faites (%1)").arg(done));
    m_doneToggle->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    m_done->setVisible(done > 0 && open);
}

void TodoPage::itemChanged(QListWidgetItem *item)
{
    if (m_rebuilding)
        return;
    const QString id = item->data(IdRole).toString();
    const bool checked = item->checkState() == Qt::Checked;
    const QString text = item->text();
    // Plus tard : le changement reconstruit les listes, item compris.
    QMetaObject::invokeMethod(this, [this, id, checked, text] {
        const int index = m_list->indexOf(id);
        if (index < 0)
            return;
        if (m_list->isDone(index) != checked)
            m_list->setDone(index, checked);
        else if (text.simplified().isEmpty())
            rebuild();   // texte effacé : on garde l'ancien
        else
            m_list->setText(index, text);
    }, Qt::QueuedConnection);
}

void TodoPage::syncOrder()
{
    if (m_rebuilding || m_orderPending)
        return;
    // Un glisser passe par plusieurs changements du modèle : on lit l'ordre une fois fini.
    m_orderPending = true;
    QTimer::singleShot(0, this, [this] {
        m_orderPending = false;
        QStringList ids;
        for (int row = 0; row < m_pending->count(); ++row)
            ids << m_pending->item(row)->data(IdRole).toString();
        m_list->reorderPending(ids);
    });
}

void TodoPage::deleteSelected()
{
    QListWidget *view = activeView();
    const int row = view->currentRow();
    const QStringList ids = selectedIds();
    m_list->remove(ids);
    if (view->count() > 0)
        view->setCurrentRow(std::min(row, view->count() - 1));
}

void TodoPage::moveSelected(int step)
{
    QListWidget *view = activeView();
    const QListWidgetItem *item = view->currentItem();
    if (!item)
        return;
    const int index = m_list->indexOf(item->data(IdRole).toString());
    m_list->move(index, index + step);
}

void TodoPage::copySelected()
{
    QStringList lines;
    for (const QString &id : selectedIds())
        lines << m_list->text(m_list->indexOf(id));
    if (!lines.isEmpty())
        QApplication::clipboard()->setText(lines.join(QLatin1Char('\n')) + QLatin1Char('\n'));
}

void TodoPage::paste()
{
    m_list->addLines(QApplication::clipboard()->text());
}

void TodoPage::addTask()
{
    if (m_list->add(m_field->text(), m_tagField->text()).isEmpty())
        return;
    m_field->clear();
    m_tagField->clear();
    m_field->setFocus();
}

void TodoPage::askTag(const QString &id)
{
    const int index = m_list->indexOf(id);
    if (index < 0)
        return;
    if (m_askTag) {   // tests
        m_list->setTag(index, m_askTag(m_list->tag(index)));
        return;
    }
    QInputDialog dialog(this);
    dialog.setWindowTitle(tr("Tag"));
    dialog.setLabelText(tr("Tag de « %1 » (%2 caractères au plus, vide : aucun) :")
                            .arg(m_list->text(index)).arg(TodoList::TagLength));
    dialog.setTextValue(m_list->tag(index));
    if (auto *edit = dialog.findChild<QLineEdit *>()) {
        edit->setMaxLength(TodoList::TagLength);
        edit->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("\\S*")), edit));
    }
    if (dialog.exec() == QDialog::Accepted)
        m_list->setTag(m_list->indexOf(id), dialog.textValue());
}

void TodoPage::focusSearch()
{
    m_search->setFocus();
    m_search->selectAll();
}

bool TodoPage::runCommand(const QString &id)
{
    // Saisie en cours : le champ garde ses propres commandes.
    if (QLineEdit *edit = focusedLineEdit()) {
        static const QHash<QString, std::function<void(QLineEdit *)>> edits = {
            {QStringLiteral("core:undo"), &QLineEdit::undo},
            {QStringLiteral("core:redo"), &QLineEdit::redo},
            {QStringLiteral("core:cut"), &QLineEdit::cut},
            {QStringLiteral("core:copy"), &QLineEdit::copy},
            {QStringLiteral("core:paste"), &QLineEdit::paste},
            {QStringLiteral("core:select-all"), &QLineEdit::selectAll},
        };
        if (const auto command = edits.value(id)) {
            command(edit);
            return true;
        }
        if (id == QLatin1String("editor:consolidate-selections")) {
            // Échap dans la modification d'une tâche : annulée, sans toucher au reste.
            if (auto *itemEditor = qobject_cast<TodoEditor *>(edit->parentWidget())) {
                itemEditor->finish(false);
                return true;
            }
            if (edit == m_search && !m_search->text().isEmpty())
                m_search->clear();
            else if ((edit == m_field || edit == m_tagField) && !edit->text().isEmpty())
                edit->clear();
            else
                m_field->setFocus();
            return true;
        }
        return false;
    }
    static const QHash<QString, std::function<void(TodoPage *)>> commands = {
        {QStringLiteral("core:undo"), [](TodoPage *p) { p->m_list->undo(); }},
        {QStringLiteral("core:redo"), [](TodoPage *p) { p->m_list->redo(); }},
        {QStringLiteral("core:copy"), [](TodoPage *p) { p->copySelected(); }},
        {QStringLiteral("core:cut"), [](TodoPage *p) { p->copySelected(); p->deleteSelected(); }},
        {QStringLiteral("core:paste"), [](TodoPage *p) { p->paste(); }},
        {QStringLiteral("core:select-all"), [](TodoPage *p) { p->activeView()->selectAll(); }},
        {QStringLiteral("editor:delete-line"), [](TodoPage *p) { p->deleteSelected(); }},
        {QStringLiteral("editor:move-line-up"), [](TodoPage *p) { p->moveSelected(-1); }},
        {QStringLiteral("editor:move-line-down"), [](TodoPage *p) { p->moveSelected(1); }},
        {QStringLiteral("editor:consolidate-selections"), [](TodoPage *p) { p->m_field->setFocus(); }},
    };
    const auto command = commands.value(id);
    if (!command)
        return false;
    command(this);
    return true;
}

bool TodoPage::focusNextPrevChild(bool next)
{
    QList<QWidget *> chain = {m_tagField, m_field};
    for (QListWidget *view : {m_pending, m_done})
        if (view->isVisible() && view->count() > 0)
            chain << view;
    chain << m_search;
    QWidget *focus = QApplication::focusWidget();
    qsizetype at = -1;
    for (qsizetype i = 0; i < chain.size(); ++i)
        if (chain.at(i) == focus || chain.at(i)->isAncestorOf(focus))
            at = i;
    if (at < 0)
        at = next ? chain.size() - 1 : 0;   // du dehors : premier ou dernier
    QWidget *target = chain.at((at + (next ? 1 : chain.size() - 1)) % chain.size());
    target->setFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
    if (auto *view = qobject_cast<QListWidget *>(target); view && !view->currentItem())
        view->setCurrentRow(0);
    return true;
}

void TodoPage::keyPressEvent(QKeyEvent *event)
{
    event->accept();
}

bool TodoPage::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::KeyPress)
        return QWidget::eventFilter(watched, event);
    const auto *key = static_cast<QKeyEvent *>(event);
    if ((watched == m_field || watched == m_search || watched == m_tagField) && key->key() == Qt::Key_Down && m_pending->isVisible()) {
        m_pending->setFocus();
        if (!m_pending->currentItem())
            m_pending->setCurrentRow(0);
        return true;
    }
    auto *view = qobject_cast<QListWidget *>(watched);
    // Pendant une modification, les touches vont à l'éditeur de la ligne, pas à la liste.
    if (!view)
        return QWidget::eventFilter(watched, event);
    switch (key->key()) {
    case Qt::Key_Delete:
    case Qt::Key_Backspace:
        deleteSelected();
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (view->currentItem())
            view->editItem(view->currentItem());
        return true;
    case Qt::Key_Up:
        if (view == m_pending && view->currentRow() <= 0 && key->modifiers() == Qt::NoModifier) {
            m_field->setFocus();
            return true;
        }
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}
