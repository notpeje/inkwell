#include "notebook/NoteTableView.h"

#include "notebook/NotebookNames.h"
#include "notebook/FrontMatter.h"
#include "notebook/NoteIndex.h"
#include "notebook/NoteTableFilter.h"
#include "notebook/NoteTemplates.h"
#include "ui/PanelHeader.h"

#include <QAbstractItemDelegate>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFile>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSaveFile>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace {

const QString TypeKey = QStringLiteral("type");
const QString LastKey = QStringLiteral("dernier");
const QString TypesKey = QStringLiteral("types");

QString noteName(const QString &file)
{
    const QString name = file.mid(file.lastIndexOf(QLatin1Char('/')) + 1);
    return name.endsWith(QLatin1String(".md"), Qt::CaseInsensitive) ? name.chopped(3) : name;
}

} // namespace

NoteTableView::NoteTableView(const NoteIndex *index, const NoteTemplates *templates, const QString &statePath, QWidget *parent)
    : QWidget(parent)
    , m_index(index)
    , m_templates(templates)
    , m_statePath(statePath)
    , m_header(new PanelHeader(tr("Revenir aux notes (échap)"), this))
    , m_types(new QComboBox(this))
    , m_filterField(new QLineEdit(this))
    , m_new(new QPushButton(tr("Nouvelle fiche…"), this))
    , m_table(new QTableView(this))
    , m_model(new NoteTableModel(this))
    , m_filter(new NoteTableFilter(this))
    , m_saveTimer(new QTimer(this))
{
    m_header->setTitle(tr("Fiches"));
    m_types->setToolTip(tr("Type des fiches : propriété « type: » des notes"));
    m_filterField->setPlaceholderText(tr("Filtrer"));
    m_filterField->setClearButtonEnabled(true);
    m_filterField->setMinimumWidth(200);
    m_header->addWidget(m_types);
    m_header->addWidget(m_filterField);
    m_header->addWidget(m_new);

    m_filter->setSourceModel(m_model);
    m_table->setModel(m_filter);
    m_table->setFrameShape(QFrame::NoFrame);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);
    m_table->setWordWrap(false);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed
                             | QAbstractItemView::AnyKeyPressed);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 14);
    QHeaderView *columns = m_table->horizontalHeader();
    columns->setSectionsMovable(true);
    columns->setFirstSectionMovable(false);   // le nom reste à gauche
    columns->setHighlightSections(false);
    columns->setMinimumHeight(fontMetrics().height() + 12);
    columns->setResizeContentsPrecision(200);   // pas toutes les lignes d'un grand cahier
    columns->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->setSortingEnabled(true);
    m_table->installEventFilter(this);
    m_filterField->installEventFilter(this);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    auto *body = new QVBoxLayout;   // aligné sur le titre
    body->setContentsMargins(10, 4, 10, 10);
    body->addWidget(m_table);
    layout->addLayout(body, 1);

    QFile file(m_statePath);
    if (file.open(QIODevice::ReadOnly))
        m_state = QJsonDocument::fromJson(file.readAll()).object();
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(1000);

    connect(m_saveTimer, &QTimer::timeout, this, &NoteTableView::saveState);
    connect(m_types, &QComboBox::activated, this, &NoteTableView::showType);
    connect(m_filterField, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_filter->setText(text);
        updateSummary();
    });
    connect(m_new, &QPushButton::clicked, this, [this] { Q_EMIT newRequested(type()); });
    connect(m_header, &PanelHeader::closeRequested, this, &NoteTableView::closeRequested);
    connect(m_table, &QTableView::doubleClicked, this, [this](const QModelIndex &index) {
        if (index.column() == NoteTableModel::NameColumn)
            openCurrent();
    });
    // Fiches changées pendant la saisie d'une case : relues ensuite.
    connect(m_table->itemDelegate(), &QAbstractItemDelegate::closeEditor, this, [this] { refresh(); }, Qt::QueuedConnection);
    connect(m_index, &NoteIndex::updated, this, [this] { refresh(); });
    connect(m_index, &NoteIndex::noteChanged, this, [this] { refresh(); });
    connect(columns, &QHeaderView::customContextMenuRequested, this, &NoteTableView::showColumnsMenu);
    connect(columns, &QHeaderView::sectionMoved, this, &NoteTableView::rememberState);
    connect(columns, &QHeaderView::sectionResized, this, &NoteTableView::rememberState);
    connect(columns, &QHeaderView::sortIndicatorChanged, this, &NoteTableView::rememberState);
}

void NoteTableView::setEditor(NoteTableModel::Editor editor)
{
    m_model->setEditor(std::move(editor));
}

QString NoteTableView::type() const
{
    return m_types->currentData().toString();
}

bool NoteTableView::isEditing() const
{
    // Caché : saisie finie, champ pas encore détruit.
    const QList<QLineEdit *> fields = m_table->viewport()->findChildren<QLineEdit *>();
    return std::any_of(fields.cbegin(), fields.cend(), [](const QLineEdit *f) { return !f->isHidden(); });
}

// --- Contenu --------------------------------------------------------------------

void NoteTableView::refresh(const QString &wanted)
{
    if (isHidden() || isEditing())
        return;
    // Types présents, sans casse : « Contact » et « contact » vont ensemble.
    QMap<QString, int> counts;
    for (const NoteIndex::Note &note : m_index->notes())
        if (const QString type = FrontMatter::value(note.content.properties, TypeKey).toLower(); !type.isEmpty())
            ++counts[type];
    QString current = wanted.toLower();
    if (!counts.contains(current))
        current = type();
    if (!counts.contains(current))
        current = m_state.value(LastKey).toString();
    m_types->clear();
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
        QString title = it.key();
        title[0] = title.at(0).toUpper();
        m_types->addItem(QStringLiteral("%1 (%2)").arg(title).arg(it.value()), it.key());
    }
    m_types->setCurrentIndex(std::max(0, m_types->findData(current)));
    m_types->setEnabled(!counts.isEmpty());
    showType();
}

void NoteTableView::showType()
{
    if (type() == m_shown) {
        fill();
        return;
    }
    m_table->setCurrentIndex({});
    m_applying = true;
    fill();
    m_shown = type();
    applyState();
    m_applying = false;
    if (!m_shown.isEmpty() && m_state.value(LastKey).toString() != m_shown) {
        m_state.insert(LastKey, m_shown);
        m_saveTimer->start();
    }
}

void NoteTableView::fill()
{
    const QString wanted = type();
    // Colonnes : d'abord dans l'ordre du modèle de note, puis les autres, les plus remplies avant.
    QStringList keys;
    QHash<QString, QString> canonical;   // nom en minuscules → nom montré
    static const QStringList hidden = QStringList{TypeKey} + NotebookNames::folderKeys();
    const auto add = [&](const QString &key) {
        if (!hidden.contains(key.toLower()) && !canonical.contains(key.toLower())) {
            canonical.insert(key.toLower(), key);
            keys << key;
        }
    };
    if (!wanted.isEmpty())
        for (const QString &key : m_templates->forType(wanted).keys)
            add(key);
    QList<NoteTableModel::Row> rows;
    QList<std::pair<QString, int>> others;
    const NoteIndex::Notes &notes = m_index->notes();
    for (auto it = notes.cbegin(); it != notes.cend(); ++it) {
        const FrontMatter::Properties &properties = it->content.properties;
        if (wanted.isEmpty() || FrontMatter::value(properties, TypeKey).toLower() != wanted)
            continue;
        rows << NoteTableModel::Row{it.key(), noteName(it.key()), {}};
        for (const auto &property : properties) {
            const QString lower = property.first.toLower();
            if (canonical.contains(lower) || hidden.contains(lower))
                continue;
            const auto known = std::find_if(others.begin(), others.end(), [&lower](const auto &o) { return o.first.toLower() == lower; });
            if (known == others.end())
                others << std::pair{property.first, 1};
            else
                ++known->second;
        }
    }
    std::stable_sort(others.begin(), others.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    for (const auto &other : std::as_const(others))
        add(other.first);
    for (NoteTableModel::Row &row : rows) {
        const FrontMatter::Properties &properties = notes.constFind(row.file)->content.properties;
        for (const auto &[key, value] : properties)
            if (const QString column = canonical.value(key.toLower()); !column.isEmpty() && !row.values.contains(column))
                row.values.insert(column, value);
    }

    const QModelIndex before = m_filter->mapToSource(m_table->currentIndex());
    const QString file = before.isValid() ? m_model->file(before.row()) : QString();
    const QString key = m_model->key(before.column());
    bool reset = false;
    const auto watch = connect(m_model, &QAbstractItemModel::modelReset, this, [&reset] { reset = true; });
    const bool applying = std::exchange(m_applying, true);   // colonnes recréées : pas un choix
    m_model->setTable(keys, rows);
    disconnect(watch);
    if (reset) {
        m_filter->sort(m_table->horizontalHeader()->sortIndicatorSection(), m_table->horizontalHeader()->sortIndicatorOrder());
        if (type() == m_shown)
            applyState();
        if (const int row = m_model->rowOf(file); row >= 0)
            m_table->setCurrentIndex(m_filter->mapFromSource(m_model->index(row, int(keys.indexOf(key)) + 1)));
    }
    m_applying = applying;
    updateSummary();
}

void NoteTableView::updateSummary()
{
    const int all = m_model->rowCount(), shown = m_filter->rowCount();
    m_header->setSummary(m_types->count() == 0 ? tr("Aucune fiche : une note en devient une avec « type: contact » dans son en-tête")
                         : all == shown        ? (all == 1 ? tr("1 fiche") : tr("%1 fiches").arg(all))
                                               : tr("%1 sur %2").arg(shown).arg(all));
}

// --- Présentation ---------------------------------------------------------------

void NoteTableView::applyState()
{
    const QJsonObject state = m_state.value(TypesKey).toObject().value(type()).toObject();
    QHeaderView *columns = m_table->horizontalHeader();
    const bool applying = std::exchange(m_applying, true);
    m_table->resizeColumnsToContents();
    const QJsonObject widths = state.value(QLatin1String("largeurs")).toObject();
    const QJsonArray hidden = state.value(QLatin1String("cachees")).toArray();
    const QString sorted = state.value(QLatin1String("tri")).toString();
    int sortColumn = NoteTableModel::NameColumn;
    for (int c = 0; c < m_model->columnCount(); ++c) {
        const QString key = m_model->key(c);
        const int width = widths.value(key).toInt();
        columns->resizeSection(c, width > 0 ? std::clamp(width, 40, 2000)
                                            : std::clamp(columns->sectionSize(c) + 16, 90, MaxInitialWidth));
        columns->setSectionHidden(c, c != NoteTableModel::NameColumn && hidden.contains(key));
        if (!key.isEmpty() && key == sorted)
            sortColumn = c;
    }
    int place = 1;
    for (const QJsonValue key : state.value(QLatin1String("ordre")).toArray())
        for (int c = 1; c < m_model->columnCount(); ++c)
            if (m_model->key(c) == key.toString() && place < columns->count())
                columns->moveSection(columns->visualIndex(c), place++);
    m_table->sortByColumn(sortColumn, state.value(QLatin1String("inverse")).toBool() ? Qt::DescendingOrder : Qt::AscendingOrder);
    m_applying = applying;
}

void NoteTableView::rememberState()
{
    if (m_applying || m_shown.isEmpty())
        return;
    const QHeaderView *columns = m_table->horizontalHeader();
    QJsonArray order, hidden;
    QJsonObject widths;
    for (int v = 0; v < columns->count(); ++v) {
        const int c = columns->logicalIndex(v);
        const QString key = m_model->key(c);
        if (c != NoteTableModel::NameColumn)
            order << key;
        if (columns->isSectionHidden(c))
            hidden << key;
        else
            widths.insert(key, columns->sectionSize(c));
    }
    QJsonObject types = m_state.value(TypesKey).toObject();
    types.insert(m_shown, QJsonObject{{QStringLiteral("ordre"), order},
                                      {QStringLiteral("cachees"), hidden},
                                      {QStringLiteral("largeurs"), widths},
                                      {QStringLiteral("tri"), m_model->key(columns->sortIndicatorSection())},
                                      {QStringLiteral("inverse"), columns->sortIndicatorOrder() == Qt::DescendingOrder}});
    m_state.insert(TypesKey, types);
    m_saveTimer->start();
}

void NoteTableView::saveState()
{
    if (!m_saveTimer->isActive() && sender() != m_saveTimer)
        return;   // rien de nouveau
    m_saveTimer->stop();
    if (m_guard && !m_guard())
        return;
    QSaveFile file(m_statePath);   // perdue : présentation par défaut
    if (file.open(QIODevice::WriteOnly)) {
        const QByteArray data = QJsonDocument(m_state).toJson();
        if (file.write(data) == data.size())
            file.commit();
    }
}

void NoteTableView::showColumnsMenu(const QPoint &position)
{
    QHeaderView *columns = m_table->horizontalHeader();
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    for (int v = 1; v < columns->count(); ++v) {
        const int c = columns->logicalIndex(v);
        QString title = m_filter->headerData(c, Qt::Horizontal).toString();
        QAction *action = menu->addAction(title.replace(QLatin1Char('&'), QLatin1String("&&")));
        action->setCheckable(true);
        action->setChecked(!columns->isSectionHidden(c));
        connect(action, &QAction::toggled, this, [this, columns, c](bool shown) {
            columns->setSectionHidden(c, !shown);
            rememberState();
        });
    }
    menu->popup(columns->mapToGlobal(position));
}

// --- Clavier --------------------------------------------------------------------

void NoteTableView::focusTable()
{
    if (!m_table->currentIndex().isValid() && m_filter->rowCount() > 0)
        m_table->setCurrentIndex(m_filter->index(0, NoteTableModel::NameColumn));
    m_table->setFocus(Qt::ShortcutFocusReason);
}

void NoteTableView::focusFilter()
{
    m_filterField->setFocus(Qt::ShortcutFocusReason);
    m_filterField->selectAll();
}

void NoteTableView::copyCell() const
{
    if (m_table->currentIndex().isValid())
        QApplication::clipboard()->setText(m_table->currentIndex().data().toString());
}

void NoteTableView::openCurrent()
{
    const QModelIndex index = m_filter->mapToSource(m_table->currentIndex());
    if (index.isValid())
        Q_EMIT openRequested(m_model->file(index.row()));
}

bool NoteTableView::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::KeyPress)
        return QWidget::eventFilter(watched, event);
    const int key = static_cast<QKeyEvent *>(event)->key();
    const bool enter = key == Qt::Key_Return || key == Qt::Key_Enter;
    if (watched == m_filterField && (enter || key == Qt::Key_Down || key == Qt::Key_Escape)) {
        if (key == Qt::Key_Escape)
            m_filterField->clear();
        m_table->setCurrentIndex({});
        focusTable();
        return true;
    }
    if (watched == m_table && enter) {
        if (m_table->currentIndex().column() == NoteTableModel::NameColumn)
            openCurrent();
        else if (m_table->currentIndex().isValid())
            m_table->edit(m_table->currentIndex());
        return true;
    }
    if (watched == m_table && key == Qt::Key_Escape) {
        Q_EMIT closeRequested();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}
