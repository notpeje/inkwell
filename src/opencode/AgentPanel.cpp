#include "opencode/AgentPanel.h"

#include "opencode/AgentRuns.h"
#include "opencode/AgentTerminals.h"
#include "ui/RoundedPanel.h"
#include "ui/ToolTip.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int VisibleRows = 5;   // au-delà, la liste défile

QString colored(const QString &text, const QColor &color)
{
    return QStringLiteral("<span style=\"color:%1\">%2</span>").arg(color.name(), text.toHtmlEscaped());
}

} // namespace

AgentPanel::AgentPanel(AgentRuns *runs, QWidget *parent)
    : QWidget(parent)
    , m_header(new QWidget(this))
    , m_content(new QWidget(m_header))
    , m_title(new QLabel(m_content))
    , m_summary(new QLabel(m_content))
    , m_calls(new QLabel(m_content))
    , m_note(new QLabel(m_content))
    , m_launch(new QWidget(m_content))
    , m_task(new QLineEdit(m_launch))
    , m_rows(new QScrollArea(m_launch))
    , m_add(new QPushButton(tr("Ajouter un dossier…"), m_launch))
    , m_remove(new QPushButton(tr("Retirer"), m_launch))
    , m_runAll(new QPushButton(tr("Tout lancer"), m_launch))
    , m_runs(runs)
    , m_terminals(new AgentTerminals(runs, this))
{
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    for (QLabel *label : {m_summary, m_calls}) {
        label->setTextFormat(Qt::RichText);   // textes du fichier échappés
        label->setWordWrap(true);
    }
    m_summary->setToolTip(tr("Règles écrites dans ce fichier ; opencode.json peut en ajouter"));
    m_note->setTextFormat(Qt::PlainText);
    m_note->setWordWrap(true);
    m_rows->setWidgetResizable(true);
    m_rows->setFrameShape(QFrame::NoFrame);
    m_rows->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *taskLine = new QHBoxLayout;
    auto *taskLabel = new QLabel(tr("Consigne"), m_launch);
    taskLabel->setBuddy(m_task);
    taskLine->addWidget(taskLabel);
    taskLine->addWidget(m_task, 1);
    m_task->setToolTip(tr("Ce que l'agent doit faire cette fois ; son fichier dit qui il est"));
    auto *buttons = new QHBoxLayout;
    buttons->addWidget(m_add);
    buttons->addWidget(m_remove);
    buttons->addStretch(1);
    buttons->addWidget(m_runAll);
    auto *launch = new QVBoxLayout(m_launch);
    launch->setContentsMargins(0, 0, 0, 0);
    launch->addLayout(taskLine);
    launch->addWidget(m_rows);
    launch->addLayout(buttons);

    auto *content = new QVBoxLayout(m_content);
    content->setContentsMargins(14, 14, 14, 12);
    content->setSpacing(8);
    for (QWidget *widget : std::initializer_list<QWidget *>{m_title, m_summary, m_calls, m_note, m_launch})
        content->addWidget(widget);
    auto *header = new QVBoxLayout(m_header);
    header->setContentsMargins(0, 0, 0, 0);
    header->addWidget(m_content);
    header->addStretch(1);
    // Le terminal a son panneau à lui, comme dans le code.
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(RoundedPanel::Gap);
    layout->addWidget(m_header);
    layout->addWidget(m_terminals, 1);
    RoundedPanel::install(m_header);
    m_content->hide();
    m_terminals->hide();

    connect(m_calls, &QLabel::linkActivated, this,
            [this](const QString &link) { Q_EMIT agentRequested(QUrl::fromPercentEncoding(link.toUtf8())); });
    connect(m_task, &QLineEdit::textEdited, this, [this](const QString &text) {
        if (m_agent)
            m_tasks.insert(m_agent->path, text);
    });
    connect(m_add, &QPushButton::clicked, this, &AgentPanel::addFolderRequested);
    connect(m_remove, &QPushButton::clicked, this, [this] { Q_EMIT removeFolderRequested(m_folder); });
    connect(m_runAll, &QPushButton::clicked, this, [this] {
        QStringList idle;
        for (const QString &folder : std::as_const(m_folders)) {
            if (m_runs->state(m_agent->path, folder) != AgentRuns::State::Running)
                idle << folder;
        }
        Q_EMIT runRequested(idle);
    });
    // Différé : la ligne dont le bouton vient d'être cliqué est refaite.
    connect(m_runs, &AgentRuns::changed, this, &AgentPanel::refresh, Qt::QueuedConnection);
}

QString AgentPanel::defaultTask()
{
    return tr("Fais ton travail dans ce dossier.");
}

QString AgentPanel::task() const
{
    const QString text = m_task->text().trimmed();
    return text.isEmpty() ? defaultTask() : text;   // opencode exige un message
}

void AgentPanel::setTheme(const Theme &theme)
{
    m_theme = theme;
    m_terminals->setTheme(AgentRuns::terminalTheme(theme));
    refresh();
}

void AgentPanel::setAgent(const std::optional<AgentCatalog::Entry> &agent, const QStringList &folders)
{
    const bool other = !agent || !m_agent || agent->path != m_agent->path;
    m_agent = agent;
    m_folders = folders;
    if (!m_folders.contains(m_folder))
        m_folder = m_folders.value(0);
    if (m_agent && other)
        m_task->setText(m_tasks.value(m_agent->path, defaultTask()));
    refresh();
}

void AgentPanel::setCurrentFolder(const QString &folder)
{
    if (!m_folders.contains(folder) || folder == m_folder)
        return;
    m_folder = folder;
    refresh();
}

QString AgentPanel::rulesText(const AgentFile &file, const Theme &theme)
{
    QStringList lines;
    if (!file.model.isEmpty())
        lines << file.model.toHtmlEscaped();
    if (file.disabled)
        lines << colored(tr("Désactivé"), theme.error);
    QStringList rules;
    for (const AgentRule &rule : file.rules) {
        if (rule.action == QLatin1String("subagent") && rule.effect == QLatin1String("allow"))
            continue;   // dits par « Appelle »
        QString what = rule.action == QLatin1String("*") ? tr("tout") : rule.action;
        if (rule.action == QLatin1String("subagent") && rule.resource == QLatin1String("*") && file.isChief())
            what = tr("autres agents");
        if (rule.resource != QLatin1String("*"))
            what += QLatin1Char(' ') + rule.resource;
        const bool ask = rule.effect == QLatin1String("ask");
        const QColor color = ask ? theme.gitModified : rule.effect == QLatin1String("deny") ? theme.error : theme.gitAdded;
        rules << QObject::tr("%1 : %2").arg(what.toHtmlEscaped(),
                                            colored(ask ? tr("ask (refusé en autonome)") : rule.effect, color));
    }
    if (!rules.isEmpty())
        lines << rules.join(QStringLiteral(" · "));
    if (file.rulesUnread)
        lines << colored(tr("Règles non comprises : lire le fichier avant de lancer"), theme.gitModified);
    else if (file.mayLeaveFolder())
        lines << colored(tr("Peut agir hors du dossier"), theme.gitModified);
    return lines.join(QStringLiteral("<br>"));
}

QWidget *AgentPanel::makeRow(const QString &folder, bool launchable)
{
    const AgentRuns::State state = m_runs->state(m_agent->path, folder);
    const bool running = state == AgentRuns::State::Running;
    auto *row = new QWidget;   // donné à la mise en page par refresh
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *name = new QPushButton(AgentRuns::shortened(folder).replace(QLatin1Char('&'), QLatin1String("&&")), row);
    name->setFlat(true);
    name->setCheckable(true);
    name->setChecked(folder == m_folder);
    name->setToolTip(ToolTip::plain(folder));
    name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    name->setStyleSheet(QStringLiteral("text-align: left; padding: 4px 8px"));
    connect(name, &QPushButton::clicked, this, [this, folder, name] {
        name->setChecked(true);
        setCurrentFolder(folder);
    }, Qt::QueuedConnection);
    layout->addWidget(name, 1);

    auto *status = new QLabel(row);
    status->setTextFormat(Qt::RichText);
    if (running)
        status->setText(colored(tr("● tourne"), m_theme.accent()));
    else if (!AgentRuns::folderError(folder).isEmpty())
        status->setText(colored(tr("introuvable"), m_theme.error));
    else if (state == AgentRuns::State::Done)
        status->setText(tr("terminé"));
    else if (!AgentRuns::isInGit(folder))
        status->setText(colored(tr("sans Git"), m_theme.gitModified));
    if (!AgentRuns::isInGit(folder))
        status->setToolTip(tr("Pas de dépôt Git : les changements de l'agent ne pourront être ni relus, ni annulés"));
    layout->addWidget(status);

    auto *open = new QPushButton(tr("Ouvrir"), row);
    open->setToolTip(tr("Ouvrir ce dossier dans le code"));
    connect(open, &QPushButton::clicked, this, [this, folder] { Q_EMIT openRequested(folder); }, Qt::QueuedConnection);
    layout->addWidget(open);
    auto *run = new QPushButton(running ? tr("Arrêter") : tr("Lancer"), row);
    run->setEnabled(running || launchable);
    // Même largeur dans les deux états : les lignes restent alignées.
    const QFontMetrics metrics = run->fontMetrics();
    run->setFixedWidth(std::max(metrics.horizontalAdvance(tr("Arrêter")), metrics.horizontalAdvance(tr("Lancer"))) + 32);
    connect(run, &QPushButton::clicked, this, [this, folder, running] {
        setCurrentFolder(folder);
        if (running)
            Q_EMIT stopRequested(folder);
        else
            Q_EMIT runRequested({folder});
    }, Qt::QueuedConnection);
    layout->addWidget(run);
    m_openButtons << open;
    m_runButtons << run;
    return row;
}

void AgentPanel::refresh()
{
    m_content->setVisible(m_agent.has_value());
    if (!m_agent) {
        m_terminals->hide();
        return;
    }
    const AgentFile &file = m_agent->agent;
    m_title->setText(file.isChief() ? tr("Exécution : chef") : tr("Exécution"));
    m_summary->setText(rulesText(file, m_theme));
    m_summary->setVisible(!m_summary->text().isEmpty());
    QStringList calls;
    for (const QString &name : file.calls())
        calls << QStringLiteral("<a style=\"color:%1\" href=\"%2\">%3</a>")
                     .arg(m_theme.accent().name(), QString::fromUtf8(QUrl::toPercentEncoding(name)), name.toHtmlEscaped());
    m_calls->setText(tr("Appelle : %1").arg(calls.join(QStringLiteral(", "))));
    m_calls->setVisible(!calls.isEmpty());

    // Changé pendant qu'il travaille : il reste à suivre et à arrêter, sans rien lancer de plus.
    const bool gone = !QFileInfo::exists(m_agent->path);
    const bool followed = gone || m_runs->runningCount(m_agent->path) > 0;
    const bool launchable = !file.isSubagent() && !file.disabled && !gone;
    m_note->setText(gone ? tr("Le fichier de cet agent a disparu : il ne peut plus être lancé.")
                  : file.disabled ? tr("Cet agent est désactivé dans son fichier.")
                                : tr("Sous-agent : il est appelé par un autre agent. « mode: all » permet aussi de le lancer seul."));
    m_note->setVisible(!launchable);
    m_launch->setVisible(launchable || followed);
    m_terminals->setVisible(launchable || followed);
    m_task->setEnabled(launchable);

    m_runButtons.clear();
    m_openButtons.clear();
    auto *rows = new QWidget;   // donné à m_rows, qui détruit le précédent
    auto *layout = new QVBoxLayout(rows);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    for (const QString &folder : std::as_const(m_folders))
        layout->addWidget(makeRow(folder, launchable));
    layout->addStretch(1);
    const int rowHeight = m_runButtons.isEmpty() ? 0 : m_runButtons.first()->sizeHint().height() + 4;
    m_rows->setFixedHeight(rowHeight * std::min<int>(VisibleRows, m_folders.size()));
    m_rows->setWidget(rows);
    rows->setAutoFillBackground(false);
    m_rows->viewport()->setAutoFillBackground(false);

    const bool everywhere = m_agent->project.isEmpty();   // sinon : son projet, et lui seul
    m_add->setVisible(everywhere && launchable);
    m_remove->setVisible(everywhere && launchable);
    m_remove->setEnabled(!m_folder.isEmpty() && m_runs->state(m_agent->path, m_folder) != AgentRuns::State::Running);
    m_runAll->setVisible(launchable && m_folders.size() > 1);
    showTerminal();
}

TerminalPanel *AgentPanel::focusedTerminal() const
{
    return m_terminals->focusedTerminal();
}

void AgentPanel::showTerminal()
{
    if (!isVisible())   // le terminal est peut-être montré dans le code
        return;
    m_terminals->showRun(m_agent->path, m_folder,
                         m_folder.isEmpty() ? tr("Ajoute un dossier où lancer cet agent.")
                                            : tr("Pas encore lancé dans %1.").arg(AgentRuns::shortened(m_folder)));
}

void AgentPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_agent)
        showTerminal();
}
