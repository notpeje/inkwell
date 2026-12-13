#include "ui/GitBranchIndicator.h"

#include "git/GitRepository.h"
#include "ui/ToolTip.h"

GitBranchIndicator::GitBranchIndicator(QWidget *parent)
    : StatusItem(parent)
{
    setClickable(true);   // choix de la branche (BranchSelector)
    hide();
}

void GitBranchIndicator::setRepository(GitRepository *repository)
{
    if (m_repository)
        disconnect(m_repository, nullptr, this, nullptr);
    m_repository = repository;
    if (repository)
        connect(repository, &GitRepository::changed, this, &GitBranchIndicator::refresh);
    refresh();
}

QString GitBranchIndicator::label(const QString &head, int ahead, int behind)
{
    QString text = QStringLiteral("⎇ ") + head;
    if (ahead > 0)
        text += QStringLiteral(" ↑%1").arg(ahead);
    if (behind > 0)
        text += QStringLiteral(" ↓%1").arg(behind);
    return text;
}

void GitBranchIndicator::refresh()
{
    if (!m_repository || !m_repository->isRepository() || !m_repository->hasStatus()) {
        hide();
        return;
    }
    const GitRepository::Status &status = m_repository->status();
    const QString head = m_repository->headName();
    setText(label(head.isEmpty() ? tr("(aucun commit)") : head, status.ahead, status.behind));

    QStringList tip;
    tip << (status.branch.isEmpty() ? tr("HEAD détaché : %1").arg(head) : tr("Branche %1").arg(head));
    if (!status.upstream.isEmpty())
        tip << tr("amont %1 : %2 en avance, %3 en retard").arg(status.upstream).arg(status.ahead).arg(status.behind);
    int changed = 0;
    for (const GitRepository::FileStatus &file : status.files) {
        if (file.index != '!')
            ++changed;
    }
    tip << tr("%n fichier(s) modifié(s) ou non suivi(s)", nullptr, changed);
    tip << tr("Cliquer pour changer de branche");
    setToolTip(ToolTip::plain(tip.join(QLatin1Char('\n'))));
    show();
}
