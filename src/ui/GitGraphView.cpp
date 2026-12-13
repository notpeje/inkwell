#include "ui/GitGraphView.h"

#include "git/GitLog.h"
#include "git/GitLogModel.h"
#include "ui/GitGraphDelegate.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

GitGraphView::GitGraphView(QWidget *parent)
    : QWidget(parent)
    , m_log(new GitLog(this))
    , m_model(new GitLogModel(this))
    , m_delegate(new GitGraphDelegate(this))
    , m_title(new QLabel(tr("Graphe Git"), this))
    , m_summary(new QLabel(this))
    , m_tree(new QTreeView(this))
{
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    m_title->setTextFormat(Qt::PlainText);
    m_summary->setTextFormat(Qt::PlainText);
    auto *refresh = new QToolButton(this);
    refresh->setText(QStringLiteral("⟳"));
    refresh->setToolTip(tr("Relire l'historique"));
    refresh->setAutoRaise(true);
    auto *close = new QToolButton(this);
    close->setText(QStringLiteral("×"));
    close->setToolTip(tr("Fermer le graphe"));
    close->setAutoRaise(true);

    auto *header = new QHBoxLayout;
    header->setContentsMargins(8, 6, 4, 6);
    auto *labels = new QVBoxLayout;
    labels->setSpacing(2);
    labels->addWidget(m_title);
    labels->addWidget(m_summary);
    header->addLayout(labels, 1);
    header->addWidget(refresh, 0, Qt::AlignTop);
    header->addWidget(close, 0, Qt::AlignTop);

    m_tree->setModel(m_model);
    m_tree->setItemDelegate(m_delegate);
    m_tree->setRootIsDecorated(false);
    m_tree->setItemsExpandable(false);
    m_tree->setAllColumnsShowFocus(true);
    // Hauteurs fixes et colonnes sans ajustement au contenu : des milliers de lignes
    // ne sont jamais toutes mesurées.
    m_tree->setUniformRowHeights(true);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    QHeaderView *columns = m_tree->header();
    columns->setStretchLastSection(false);
    columns->setSectionResizeMode(GitLogModel::DescriptionColumn, QHeaderView::Stretch);
    const QFontMetrics fm(m_tree->font());
    columns->resizeSection(GitLogModel::AuthorColumn, fm.horizontalAdvance(QStringLiteral("M")) * 12);
    columns->resizeSection(GitLogModel::DateColumn, fm.horizontalAdvance(QStringLiteral("2026-12-13 00:00")) + 16);
    columns->resizeSection(GitLogModel::OidColumn, fm.horizontalAdvance(QStringLiteral("0000000")) + 16);
    m_tree->installEventFilter(this);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(header);
    layout->addWidget(m_tree, 1);

    connect(m_log, &GitLog::loaded, this, &GitGraphView::onLoaded);
    connect(m_tree, &QTreeView::doubleClicked, this, &GitGraphView::copyOid);
    connect(refresh, &QToolButton::clicked, this, &GitGraphView::reload);
    connect(close, &QToolButton::clicked, this, &GitGraphView::closeRequested);
}

void GitGraphView::setTheme(const Theme &theme)
{
    m_delegate->setTheme(theme);
    m_tree->viewport()->update();
}

void GitGraphView::setDir(const QString &dir)
{
    m_log->setDir(dir);
    m_title->setText(dir.isEmpty() ? tr("Graphe Git")
                                   : tr("Graphe Git — %1").arg(QDir(dir).dirName()));
    updateSummary();
}

QString GitGraphView::dir() const
{
    return m_log->dir();
}

void GitGraphView::reload()
{
    if (m_model->rowCount() == 0)
        m_summary->setText(tr("Lecture de l'historique…"));
    m_log->reload();
}

QString GitGraphView::summary() const
{
    return m_summary->text();
}

void GitGraphView::focusList()
{
    m_tree->setFocus(Qt::ShortcutFocusReason);
}

void GitGraphView::onLoaded(bool changed)
{
    if (changed) {
        // La sélection suit son commit d'un historique à l'autre.
        const QString selected = m_tree->currentIndex().data(GitLogModel::OidRole).toString();
        m_model->setCommits(m_log->commits());
        const int row = selected.isEmpty() ? -1 : m_model->rowOf(selected);
        if (row >= 0)
            m_tree->setCurrentIndex(m_model->index(row, 0));
    }
    updateSummary();
}

void GitGraphView::updateSummary()
{
    const int count = m_model->rowCount();
    if (count == 0) {
        m_summary->setText(m_log->error().isEmpty() ? tr("Aucun commit") : m_log->error());
        return;
    }
    QString text = count == 1 ? tr("1 commit") : tr("%1 commits").arg(count);
    if (count >= GitLog::MaxCount)
        text = tr("%1 plus récents").arg(text);
    m_summary->setText(text);
}

void GitGraphView::copyOid(const QModelIndex &index)
{
    const QString oid = index.data(GitLogModel::OidRole).toString();
    if (oid.isEmpty())
        return;
    QApplication::clipboard()->setText(oid);
    Q_EMIT message(tr("Commit %1 copié").arg(oid.left(7)));
}

bool GitGraphView::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_tree && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        auto *key = static_cast<QKeyEvent *>(event);
        const bool escape = key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier;
        const bool enter = (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)
                           && key->modifiers() == Qt::NoModifier;
        if (escape || enter) {
            // Échap reste à la page (et pas au raccourci de l'éditeur).
            if (event->type() == QEvent::ShortcutOverride) {
                event->accept();
                return true;
            }
            if (escape)
                Q_EMIT closeRequested();
            else
                copyOid(m_tree->currentIndex());
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
