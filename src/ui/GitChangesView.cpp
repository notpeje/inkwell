#include "ui/GitChangesView.h"

#include "ui/AppStyle.h"
#include "ui/DiffView.h"
#include "ui/PanelButton.h"
#include "ui/PanelHeader.h"
#include "ui/ToolTip.h"

#include <QCheckBox>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int PathRole = Qt::UserRole;

QString kindText(const GitChanges::File &file)
{
    const GitRepository::FileStatus s = file.status;
    if (s.index == 'U' || s.worktree == 'U')
        return GitChangesView::tr("conflit");
    if (file.isUntracked() || s.index == 'A')
        return GitChangesView::tr("nouveau");
    if (s.index == 'D' || s.worktree == 'D')
        return GitChangesView::tr("supprimé");
    return GitChangesView::tr("modifié");
}

// Un nom de fichier peut contenir un saut de ligne : une seule ligne à l'écran.
QString displayPath(QString path)
{
    for (QChar &c : path) {
        if (c.category() == QChar::Other_Control)
            c = QChar(0xFFFD);
    }
    return path;
}

} // namespace

GitChangesView::GitChangesView(QWidget *parent)
    : QWidget(parent)
    , m_changes(new GitChanges(this))
    , m_header(new PanelHeader(tr("Fermer les changements"), this))
    , m_list(new QTreeWidget(this))
    , m_diff(new DiffView(this))
    , m_message(new QPlainTextEdit(this))
    , m_all(new QCheckBox(tr("Tout"), this))
    , m_commit(new QPushButton(tr("Commiter"), this))
{
    m_header->setTitle(tr("Changements"));
    auto *refresh = new PanelButton(PanelButton::Glyph::Refresh, tr("Relire les changements"), m_header);
    m_header->addWidget(refresh);

    m_list->setColumnCount(2);
    m_list->setHeaderHidden(true);
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setTextElideMode(Qt::ElideMiddle);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_list->installEventFilter(this);
    m_diff->installEventFilter(this);
    m_message->installEventFilter(this);

    m_message->setPlaceholderText(tr("Message du commit"));
    m_message->setTabChangesFocus(true);
    m_message->setFixedHeight(m_message->fontMetrics().lineSpacing() * 3 + 16);
    m_all->setToolTip(tr("Indexer ou retirer tous les fichiers"));
    m_commit->setToolTip(tr("Commiter les fichiers cochés (ctrl-entrée). Les hooks Git ne sont pas lancés."));

    auto *split = new QSplitter(Qt::Vertical, this);
    split->addWidget(m_list);
    split->addWidget(m_diff);
    split->setChildrenCollapsible(false);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 2);

    auto *row = new QHBoxLayout;
    row->addWidget(m_all);
    row->addStretch(1);
    row->addWidget(m_commit);
    auto *bottom = new QVBoxLayout;
    bottom->setContentsMargins(10, 8, 10, 10);
    bottom->setSpacing(6);
    bottom->addWidget(m_message);
    bottom->addLayout(row);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(split, 1);
    layout->addLayout(bottom);

    connect(m_header, &PanelHeader::closeRequested, this, &GitChangesView::closeRequested);
    connect(refresh, &PanelButton::clicked, this, &GitChangesView::reload);
    connect(m_changes, &GitChanges::filesChanged, this, &GitChangesView::fill);
    connect(m_changes, &GitChanges::diffReady, this, [this](const QString &path, const QString &text) {
        if (path == m_shownPath)
            m_diff->showText(text);
    });
    connect(m_changes, &GitChanges::committed, this, [this] {
        m_message->clear();
        Q_EMIT message(tr("Commit créé"));
        Q_EMIT repositoryChanged();
    });
    connect(m_changes, &GitChanges::failed, this, [this](const QString &error) {
        fill();   // les cases reviennent à l'état réel
        Q_EMIT errorOccurred(error);
    });
    connect(m_list, &QTreeWidget::currentItemChanged, this, [this] { showCurrent(); });
    connect(m_list, &QTreeWidget::itemActivated, this, [this] { openCurrent(firstChangedLine()); });
    connect(m_list, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item, int column) {
        const GitChanges::File *file = m_filling || column != 0 ? nullptr : fileOf(item);
        if (!file)
            return;
        m_changes->setStaged({file->path}, item->checkState(0) == Qt::Checked);
        Q_EMIT repositoryChanged();
    });
    connect(m_all, &QCheckBox::clicked, this, [this] {
        const bool stage = std::any_of(m_changes->files().cbegin(), m_changes->files().cend(), [](const GitChanges::File &f) {
            return !f.isFolder() && f.staged != GitChanges::Staged::Yes;
        });
        QStringList paths;
        for (const GitChanges::File &f : m_changes->files()) {
            if (!f.isFolder())
                paths << f.path;
        }
        m_changes->setStaged(paths, stage);
        Q_EMIT repositoryChanged();
    });
    connect(m_diff, &DiffView::lineClicked, this, &GitChangesView::openCurrent);
    connect(m_message, &QPlainTextEdit::textChanged, this, &GitChangesView::updateControls);
    connect(m_commit, &QPushButton::clicked, this, [this] {
        m_commit->setEnabled(false);   // un seul commit par clic
        m_changes->commit(m_message->toPlainText().trimmed());
    });

    setTheme(m_theme);
    fill();
}

void GitChangesView::setTheme(const Theme &theme)
{
    m_theme = theme;
    m_diff->setTheme(theme);
    fill();
}

QString GitChangesView::summary() const
{
    return m_header->summary();
}

void GitChangesView::setDir(const QString &dir)
{
    if (dir == m_changes->dir())
        return;
    m_message->clear();   // écrit pour un autre dépôt
    m_changes->setDir(dir);
}

void GitChangesView::reload()
{
    m_changes->reload();
    showCurrent();   // le contenu a pu changer sans que la liste change
}

void GitChangesView::focusList()
{
    m_list->setFocus(Qt::ShortcutFocusReason);
}

const GitChanges::File *GitChangesView::fileOf(const QTreeWidgetItem *item) const
{
    if (!item)
        return nullptr;
    const QString path = item->data(0, PathRole).toString();
    const QList<GitChanges::File> &files = m_changes->files();
    const auto it = std::find_if(files.cbegin(), files.cend(), [&path](const GitChanges::File &f) { return f.path == path; });
    return it == files.cend() ? nullptr : &*it;
}

void GitChangesView::fill()
{
    const QString selected = m_shownPath;
    const int row = std::max(0, m_list->indexOfTopLevelItem(m_list->currentItem()));
    m_filling = true;
    {
        const QSignalBlocker blocker(m_list);
        m_list->clear();
        QTreeWidgetItem *current = nullptr;
        for (const GitChanges::File &file : m_changes->files()) {
            auto *item = new QTreeWidgetItem(m_list, {displayPath(file.path), kindText(file)});
            item->setData(0, PathRole, file.path);
            item->setToolTip(0, ToolTip::plain(displayPath(file.path)));
            if (file.isFolder()) {
                item->setFlags(item->flags() & ~Qt::ItemIsUserCheckable);
            } else {
                item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
                item->setCheckState(0, file.staged == GitChanges::Staged::Yes      ? Qt::Checked
                                       : file.staged == GitChanges::Staged::Partly ? Qt::PartiallyChecked
                                                                                   : Qt::Unchecked);
            }
            const bool conflict = file.status.index == 'U' || file.status.worktree == 'U';
            const bool added = file.isUntracked() || file.status.index == 'A';
            item->setForeground(1, conflict ? m_theme.gitConflict : added ? m_theme.gitAdded : m_theme.gitModified);
            if (file.path == selected)
                current = item;
        }
        // Fichier commité ou rétabli : le suivant prend sa place.
        if (!current && m_list->topLevelItemCount() > 0)
            current = m_list->topLevelItem(std::min(row, m_list->topLevelItemCount() - 1));
        m_list->setCurrentItem(current);
    }
    m_filling = false;
    showCurrent();
    updateControls();
}

void GitChangesView::updateControls()
{
    const QList<GitChanges::File> &files = m_changes->files();
    const auto staged = std::count_if(files.cbegin(), files.cend(),
                                      [](const GitChanges::File &f) { return f.staged != GitChanges::Staged::No; });
    const bool all = !files.isEmpty() && std::all_of(files.cbegin(), files.cend(), [](const GitChanges::File &f) {
        return f.staged == GitChanges::Staged::Yes;
    });
    m_all->setEnabled(!files.isEmpty());
    m_all->setCheckState(all ? Qt::Checked : staged > 0 ? Qt::PartiallyChecked : Qt::Unchecked);
    m_commit->setEnabled(staged > 0 && !m_message->toPlainText().trimmed().isEmpty());
    m_header->setSummary(files.isEmpty() ? tr("Aucun changement")
                                         : tr("%1 fichier(s), %2 indexé(s)").arg(files.size()).arg(staged));
}

void GitChangesView::showCurrent()
{
    const GitChanges::File *file = fileOf(m_list->currentItem());
    m_shownPath = file ? file->path : QString();
    if (file)
        m_changes->requestDiff(*file);
    else
        m_diff->showText({});
}

int GitChangesView::firstChangedLine() const
{
    const QStringList lines = m_diff->text().split(QLatin1Char('\n'));
    bool inHunk = false;
    for (int i = 0; i < lines.size(); ++i) {
        const QString &line = lines.at(i);
        inHunk = inHunk || line.startsWith(QLatin1String("@@ "));
        if (inHunk && (line.startsWith(QLatin1Char('+')) || line.startsWith(QLatin1Char('-'))))
            return DiffView::newLineAt(m_diff->text(), i);
    }
    return 0;
}

void GitChangesView::openCurrent(int line)
{
    if (m_shownPath.isEmpty())
        return;
    const QString path = QDir(m_changes->dir()).filePath(m_shownPath);
    if (!QFileInfo(path).isFile()) {
        Q_EMIT message(tr("Ce fichier n'est plus sur le disque"));
        return;
    }
    Q_EMIT openRequested(path, line);
}

bool GitChangesView::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::ShortcutOverride && event->type() != QEvent::KeyPress)
        return QWidget::eventFilter(watched, event);
    auto *key = static_cast<QKeyEvent *>(event);
    const bool escape = key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier;
    const bool commit = watched == m_message && (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)
                        && (key->modifiers() & ~Qt::KeypadModifier) == Qt::ControlModifier;
    if (escape || commit) {
        // Gardées par la page (et pas par les raccourcis de la fenêtre).
        if (event->type() == QEvent::ShortcutOverride)
            event->accept();
        else if (escape)
            Q_EMIT closeRequested();
        else
            m_commit->click();
        return true;
    }
    // Copier, coller, annuler… dans le message et copier dans le diff : au texte, pas aux
    // commandes de l'éditeur.
    if (event->type() == QEvent::ShortcutOverride && key->modifiers() == Qt::ControlModifier) {
        const QList<int> keys = watched == m_message ? QList<int>{Qt::Key_C, Qt::Key_V, Qt::Key_X, Qt::Key_A, Qt::Key_Z, Qt::Key_Y}
                              : watched == m_diff    ? QList<int>{Qt::Key_C, Qt::Key_A}
                                                     : QList<int>{};
        if (keys.contains(key->key())) {
            event->accept();
            return false;
        }
    }
    return QWidget::eventFilter(watched, event);
}
