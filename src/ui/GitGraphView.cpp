#include "ui/GitGraphView.h"

#include "editor/CodeFont.h"
#include "git/GitLog.h"
#include "git/GitLogModel.h"
#include "git/GitShow.h"
#include "ui/AppStyle.h"
#include "ui/DetailHeader.h"
#include "ui/GitGraphDelegate.h"
#include "ui/PanelButton.h"
#include "ui/PanelHeader.h"

#include <Qsci/qscilexerdiff.h>
#include <Qsci/qsciscintilla.h>

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QHeaderView>
#include <QKeyEvent>
#include <QSplitter>
#include <QTimer>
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
    , m_header(new PanelHeader(tr("Fermer le graphe"), this))
    , m_split(new QSplitter(Qt::Vertical, this))
    , m_tree(new QTreeView(m_split))
    , m_diff(new QsciScintilla(m_split))
    , m_detail(new DetailHeader(this))
    , m_lexer(new QsciLexerDiff(m_diff))
    , m_showTimer(new QTimer(this))
{
    m_header->setTitle(tr("Graphe Git"));
    auto *refresh = new PanelButton(PanelButton::Glyph::Refresh, tr("Relire l'historique"), m_header);
    m_header->addWidget(refresh);

    m_tree->setModel(m_model);
    m_tree->setItemDelegate(m_delegate);
    m_tree->setRootIsDecorated(false);
    m_tree->setItemsExpandable(false);
    // Hauteurs fixes et colonnes sans ajustement au contenu : des milliers de lignes
    // ne sont jamais toutes mesurées.
    m_tree->setUniformRowHeights(true);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    // Une seule colonne : le délégué y met la date ; auteur et commit sont dans le détail.
    m_tree->setHeaderHidden(true);
    for (int column = 0; column < GitLogModel::ColumnCount; ++column)
        m_tree->setColumnHidden(column, column != GitLogModel::DescriptionColumn);
    m_tree->header()->setStretchLastSection(true);
    m_tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_tree->setMouseTracking(true);   // survol
    AppStyle::setAiry(m_tree);

    // Détail du commit choisi, au-dessus de ses modifications.
    auto *detail = new QWidget(m_split);
    auto *detailLayout = new QVBoxLayout(detail);
    detailLayout->setContentsMargins(0, 0, 0, 0);
    detailLayout->setSpacing(0);
    detailLayout->addWidget(m_detail);
    detailLayout->addWidget(m_diff, 1);
    m_tree->installEventFilter(this);

    // Modifications : texte en lecture seule, coloration des diffs, sans marges.
    m_diff->setReadOnly(true);
    m_diff->setFrameShape(QFrame::NoFrame);
    m_diff->setMarginWidth(0, 0);
    m_diff->setMarginWidth(1, 0);
    m_diff->setMarginWidth(2, 0);
    m_diff->setCaretLineVisible(false);
    m_diff->SendScintilla(QsciScintillaBase::SCI_SETMARGINLEFT, 0UL, 12L);
    m_diff->setWrapMode(QsciScintilla::WrapNone);
    m_diff->setUtf8(true);
    m_diff->installEventFilter(this);

    m_split->addWidget(m_tree);
    m_split->addWidget(detail);
    m_split->setChildrenCollapsible(false);
    m_split->setStretchFactor(0, 1);
    m_split->setStretchFactor(1, 1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(m_split, 1);

    m_showTimer->setSingleShot(true);
    m_showTimer->setInterval(80);
    connect(m_showTimer, &QTimer::timeout, this, [this] { showCurrent(); });
    connect(m_tree->selectionModel(), &QItemSelectionModel::currentChanged, m_showTimer, qOverload<>(&QTimer::start));
    connect(m_show, &GitShow::shown, this, &GitGraphView::onShown);
    connect(m_log, &GitLog::loaded, this, &GitGraphView::onLoaded);
    connect(refresh, &PanelButton::clicked, this, &GitGraphView::reload);
    connect(m_header, &PanelHeader::closeRequested, this, &GitGraphView::closeRequested);

    setTheme(Theme::dark());
    m_detail->clear();
    setDiffText(tr("Choisir un commit pour voir ses modifications."));
}

void GitGraphView::setTheme(const Theme &theme)
{
    m_delegate->setTheme(theme);
    m_tree->viewport()->update();

    const QFont font = CodeFont::withoutLigatures(CodeFont::font());   // « +++ » et « --- » tels quels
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
        m_detail->clear();
        setDiffText(tr("Choisir un commit pour voir ses modifications."));
    }
    m_log->setDir(dir);
    m_show->setDir(dir);
    m_header->setTitle(dir.isEmpty() ? tr("Graphe Git")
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
        m_header->setSummary(tr("Lecture de l'historique…"));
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
    return m_header->summary();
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
        m_header->setSummary(m_log->error().isEmpty() ? tr("Aucun commit") : m_log->error());
        return;
    }
    QString text = count == 1 ? tr("1 commit") : tr("%1 commits").arg(count);
    if (count >= GitLog::MaxCount)
        text = tr("%1 plus récents").arg(text);
    m_header->setSummary(text);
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
    const GitLog::Commit &commit = m_model->commit(current.row());
    if (working) {
        m_detail->setTexts(commit.subject, {});
        m_show->showWorkingChanges(m_hasHead);
    } else {
        m_detail->setTexts(commit.subject, QStringLiteral("%1 · %2 · %3").arg(key.left(7), GitLogModel::formatTime(commit.time),
                                                                      commit.author));
        m_show->showCommit(key);
    }
}

QString GitGraphView::details() const
{
    return m_detail->details();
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
