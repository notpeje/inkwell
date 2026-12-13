#include "ui/SearchResultsView.h"

#include "editor/TextSearch.h"
#include "ui/SearchResultDelegate.h"
#include "ui/ToolTip.h"

#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {

constexpr int FileIndexRole = Qt::UserRole + 20;
constexpr int HitIndexRole = Qt::UserRole + 21;

const QChar ellipsis(0x2026);

} // namespace

SearchResultsView::SearchResultsView(QWidget *parent)
    : QWidget(parent)
    , m_title(new QLabel(this))
    , m_summary(new QLabel(this))
    , m_replaceAll(new QPushButton(tr("Tout remplacer"), this))
    , m_tree(new QTreeWidget(this))
    , m_delegate(new SearchResultDelegate(this))
{
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    m_title->setTextFormat(Qt::PlainText);
    m_summary->setTextFormat(Qt::PlainText);
    m_replaceAll->setToolTip(tr("Remplacer toutes les occurrences de la liste"));
    m_replaceAll->hide();
    auto *close = new QToolButton(this);
    close->setText(QStringLiteral("×"));
    close->setToolTip(tr("Fermer les résultats"));
    close->setAutoRaise(true);

    auto *header = new QHBoxLayout;
    header->setContentsMargins(8, 6, 4, 6);
    auto *labels = new QVBoxLayout;
    labels->setSpacing(2);
    labels->addWidget(m_title);
    labels->addWidget(m_summary);
    header->addLayout(labels, 1);
    header->addWidget(m_replaceAll);
    header->addWidget(close, 0, Qt::AlignTop);

    m_tree->setHeaderHidden(true);
    m_tree->setColumnCount(1);
    m_tree->setRootIsDecorated(true);
    // Pas de colonne ajustée au contenu ni de hauteurs variables : avec des milliers de
    // lignes, chaque changement ferait remesurer toutes les lignes (gel de l'interface).
    // Les lignes sont déjà raccourcies autour de l'occurrence.
    m_tree->setUniformRowHeights(true);
    m_tree->setItemDelegate(m_delegate);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_tree->header()->setStretchLastSection(true);
    m_delegate->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_delegate->setReplacementProvider([this](const QModelIndex &index) -> QVariant {
        if (!m_preview)
            return {};
        const QVariant f = index.data(FileIndexRole);
        const QVariant h = index.data(HitIndexRole);
        if (!f.isValid() || !h.isValid() || f.toInt() >= m_files.size()
            || h.toInt() >= m_files.at(f.toInt()).hits.size())
            return {};
        return shownReplacement(m_files.at(f.toInt()).hits.at(h.toInt()));
    });

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(header);
    layout->addWidget(m_tree, 1);

    connect(m_tree, &QTreeWidget::itemClicked, this, &SearchResultsView::onItemActivated);
    connect(m_tree, &QTreeWidget::itemActivated, this, &SearchResultsView::onItemActivated);
    connect(m_replaceAll, &QPushButton::clicked, this, &SearchResultsView::replaceAllRequested);
    connect(close, &QToolButton::clicked, this, &SearchResultsView::closeRequested);
}

void SearchResultsView::setTheme(const Theme &theme)
{
    m_delegate->setTheme(theme);
    m_tree->viewport()->update();
}

void SearchResultsView::begin(const QString &title)
{
    m_files.clear();
    m_tree->clear();
    m_title->setText(title);
    m_summary->clear();
    m_replaceAll->setEnabled(false);
}

void SearchResultsView::addFile(const FileHits &file)
{
    m_files << file;
    QTreeWidgetItem *item = makeFileItem(file, static_cast<int>(m_files.size() - 1));
    m_tree->addTopLevelItem(item);
    item->setExpanded(true);   // sans effet avant l'insertion
    m_replaceAll->setEnabled(true);
}

void SearchResultsView::setFiles(const QList<FileHits> &files)
{
    m_files.clear();
    m_tree->clear();
    for (const FileHits &f : files)
        addFile(f);
    m_replaceAll->setEnabled(!files.isEmpty());
}

QTreeWidgetItem *SearchResultsView::makeFileItem(const FileHits &file, int fileIndex)
{
    auto *item = new QTreeWidgetItem;
    item->setText(0, QStringLiteral("%1 (%2)").arg(file.displayName).arg(file.hits.size()));
    item->setToolTip(0, ToolTip::plain(file.path));
    QFont bold = m_tree->font();
    bold.setBold(true);
    item->setFont(0, bold);
    item->setData(0, FileIndexRole, fileIndex);
    for (int i = 0; i < file.hits.size(); ++i) {
        auto *child = new QTreeWidgetItem(item);
        child->setData(0, FileIndexRole, fileIndex);
        child->setData(0, HitIndexRole, i);
        fillHitItem(child, file.hits.at(i));
    }
    return item;
}

void SearchResultsView::fillHitItem(QTreeWidgetItem *item, const SearchHit &hit) const
{
    // Ligne raccourcie autour de l'occurrence, sans l'indentation.
    const QString &line = hit.lineText;
    qsizetype from = 0;
    while (from < hit.column && line.at(from).isSpace())
        ++from;
    QString before = line.mid(from, hit.column - from);
    if (before.size() > ContextBefore)
        before = ellipsis + before.right(ContextBefore);
    QString after = line.mid(hit.column + hit.length);
    if (after.size() > ContextAfter)
        after = after.left(ContextAfter) + ellipsis;
    item->setData(0, SearchResultDelegate::LineRole, hit.line + 1);
    item->setData(0, SearchResultDelegate::BeforeRole, before);
    item->setData(0, SearchResultDelegate::MatchRole, line.mid(hit.column, hit.length));
    item->setData(0, SearchResultDelegate::AfterRole, after);
    item->setToolTip(0, ToolTip::plain(line.trimmed().left(500)));
}

void SearchResultsView::setSummary(const QString &summary)
{
    m_summary->setText(summary);
}

void SearchResultsView::setReplacement(const QString &replacement, bool regex, bool enabled)
{
    if (replacement == m_replacement && regex == m_regex && enabled == m_preview)
        return;
    m_replacement = replacement;
    m_regex = regex;
    m_preview = enabled;
    m_replaceAll->setVisible(enabled);
    m_tree->viewport()->update();   // le délégué recalcule les lignes visibles
}

QString SearchResultsView::shownReplacement(const SearchHit &hit) const
{
    // Sur une ligne : les sauts de ligne sont montrés par ↵.
    return replacementFor(hit).replace(QLatin1Char('\n'), QChar(0x21b5));
}

QString SearchResultsView::replacementFor(const SearchHit &hit) const
{
    if (!m_preview)
        return {};
    if (!m_regex)
        return m_replacement;
    return TextSearch::expand(m_replacement,
                              [&hit](int n) { return n < hit.captures.size() ? hit.captures.at(n) : QString(); });
}

int SearchResultsView::hitCount() const
{
    int n = 0;
    for (const FileHits &f : m_files)
        n += static_cast<int>(f.hits.size());
    return n;
}

QString SearchResultsView::title() const
{
    return m_title->text();
}

QString SearchResultsView::summary() const
{
    return m_summary->text();
}

QString SearchResultsView::displayedText(int file, int hit) const
{
    const QTreeWidgetItem *item = m_tree->topLevelItem(file)->child(hit);
    using D = SearchResultDelegate;
    QString middle = item->data(0, D::MatchRole).toString();
    if (m_preview)
        middle += QStringLiteral("→") + shownReplacement(m_files.at(file).hits.at(hit));
    return item->data(0, D::BeforeRole).toString() + QLatin1Char('[') + middle + QLatin1Char(']')
         + item->data(0, D::AfterRole).toString();
}

void SearchResultsView::onItemActivated(QTreeWidgetItem *item)
{
    if (!item || !item->data(0, HitIndexRole).isValid())
        return;
    Q_EMIT hitActivated(item->data(0, FileIndexRole).toInt(), item->data(0, HitIndexRole).toInt());
}
