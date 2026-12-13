#include "ui/GitGraphView.h"

#include "git/GitLog.h"
#include "git/GitLogModel.h"
#include "git/GitShow.h"
#include "ui/GitGraphDelegate.h"

#include <Qsci/qscilexerdiff.h>
#include <Qsci/qsciscintilla.h>

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QSplitter>
#include <QTimer>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

namespace {

// Clé de la ligne des modifications en cours (un oid est en hexadécimal).
const QString WorkingKey = QStringLiteral("working");

} // namespace

GitGraphView::GitGraphView(QWidget *parent)
    : QWidget(parent)
    , m_log(new GitLog(this))
    , m_model(new GitLogModel(this))
    , m_delegate(new GitGraphDelegate(this))
    , m_show(new GitShow(this))
    , m_title(new QLabel(tr("Graphe Git"), this))
    , m_summary(new QLabel(this))
    , m_split(new QSplitter(Qt::Vertical, this))
    , m_tree(new QTreeView(m_split))
    , m_diff(new QsciScintilla(m_split))
    , m_lexer(new QsciLexerDiff(m_diff))
    , m_showTimer(new QTimer(this))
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

    // Modifications : texte en lecture seule, coloration des diffs, sans marges.
    m_diff->setReadOnly(true);
    m_diff->setFrameShape(QFrame::NoFrame);
    m_diff->setMarginWidth(0, 0);
    m_diff->setMarginWidth(1, 0);
    m_diff->setMarginWidth(2, 0);
    m_diff->setCaretLineVisible(false);
    m_diff->setWrapMode(QsciScintilla::WrapNone);
    m_diff->setUtf8(true);
    m_diff->installEventFilter(this);

    m_split->addWidget(m_tree);
    m_split->addWidget(m_diff);
    m_split->setChildrenCollapsible(false);
    m_split->setStretchFactor(0, 1);
    m_split->setStretchFactor(1, 1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(header);
    layout->addWidget(m_split, 1);

    m_showTimer->setSingleShot(true);
    m_showTimer->setInterval(80);
    connect(m_showTimer, &QTimer::timeout, this, [this] { showCurrent(); });
    connect(m_tree->selectionModel(), &QItemSelectionModel::currentChanged, m_showTimer, qOverload<>(&QTimer::start));
    connect(m_show, &GitShow::shown, this, &GitGraphView::onShown);
    connect(m_log, &GitLog::loaded, this, &GitGraphView::onLoaded);
    connect(refresh, &QToolButton::clicked, this, &GitGraphView::reload);
    connect(close, &QToolButton::clicked, this, &GitGraphView::closeRequested);

    setTheme(Theme::dark());
    setDiffText(tr("Choisir un commit pour voir ses modifications."));
}

void GitGraphView::setTheme(const Theme &theme)
{
    m_delegate->setTheme(theme);
    m_tree->viewport()->update();

    const QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    theme.applyToLexer(m_lexer, font);
    m_lexer->setColor(theme.comment, QsciLexerDiff::Comment);
    m_lexer->setColor(theme.keyword, QsciLexerDiff::Command);
    m_lexer->setColor(theme.definition, QsciLexerDiff::Header);
    m_lexer->setColor(theme.operatorColor, QsciLexerDiff::Position);
    m_lexer->setColor(theme.gitAdded, QsciLexerDiff::LineAdded);
    m_lexer->setColor(theme.gitConflict, QsciLexerDiff::LineRemoved);
    m_lexer->setColor(theme.gitModified, QsciLexerDiff::LineChanged);
    m_diff->setLexer(m_lexer);
    theme.applyToEditor(m_diff);
}

void GitGraphView::setDir(const QString &dir)
{
    if (dir != m_log->dir()) {
        m_shownKey.clear();
        setDiffText(tr("Choisir un commit pour voir ses modifications."));
    }
    m_log->setDir(dir);
    m_show->setDir(dir);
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

void GitGraphView::setWorkingChanges(bool present, const QString &headOid)
{
    m_hasHead = !headOid.isEmpty();
    const bool wasWorking = m_model->isWorkingRow(m_tree->currentIndex().row());
    const QString selected = m_tree->currentIndex().data(GitLogModel::OidRole).toString();
    const bool rowChanged = present != m_model->hasWorkingChanges();
    m_model->setWorkingChanges(present, headOid);
    if (rowChanged || wasWorking) {
        // Remise à zéro du modèle : la ligne courante est rétablie.
        if (wasWorking && present)
            m_tree->setCurrentIndex(m_model->index(0, 0));
        else if (!selected.isEmpty() && m_model->rowOf(selected) >= 0)
            m_tree->setCurrentIndex(m_model->index(m_model->rowOf(selected), 0));
    }
    // Les modifications en cours ont pu changer : relues si elles sont montrées.
    if (wasWorking)
        showCurrent(true);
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
        const QModelIndex current = m_tree->currentIndex();
        const bool wasWorking = m_model->isWorkingRow(current.row());
        const QString selected = current.data(GitLogModel::OidRole).toString();
        m_model->setCommits(m_log->commits());
        const int row = wasWorking ? 0 : selected.isEmpty() ? -1 : m_model->rowOf(selected);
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

void GitGraphView::showCurrent(bool force)
{
    m_showTimer->stop();
    const QModelIndex current = m_tree->currentIndex();
    const bool working = m_model->isWorkingRow(current.row());
    const QString key = working ? WorkingKey : current.data(GitLogModel::OidRole).toString();
    if (key.isEmpty() || (key == m_shownKey && !force))
        return;
    m_shownKey = key;
    if (working)
        m_show->showWorkingChanges(m_hasHead);
    else
        m_show->showCommit(key);
}

void GitGraphView::onShown(const QString &text)
{
    setDiffText(text);
}

void GitGraphView::setDiffText(const QString &text)
{
    // Relecture du même texte (modifications en cours inchangées) : la position reste.
    if (text == m_diff->text())
        return;
    m_diff->setReadOnly(false);
    m_diff->setText(text);
    m_diff->setReadOnly(true);
    m_diff->setCursorPosition(0, 0);
}

bool GitGraphView::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == m_tree || watched == m_diff)
        && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        auto *key = static_cast<QKeyEvent *>(event);
        // Dans le diff, ctrl-c et ctrl-a restent au texte (pas aux commandes de l'éditeur).
        if (watched == m_diff && event->type() == QEvent::ShortcutOverride
            && key->modifiers() == Qt::ControlModifier && (key->key() == Qt::Key_C || key->key() == Qt::Key_A)) {
            event->accept();
            return false;
        }
        const bool escape = key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier;
        // ctrl-c dans la liste : le commit (dans le diff, la sélection de texte, comme partout).
        const bool copy = watched == m_tree && key->key() == Qt::Key_C && key->modifiers() == Qt::ControlModifier;
        if (escape || copy) {
            // Gardées par la page (et pas par les raccourcis de la fenêtre).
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
