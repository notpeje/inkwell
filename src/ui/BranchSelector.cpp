#include "ui/BranchSelector.h"

#include <QLineEdit>

#include <algorithm>

BranchSelector::BranchSelector(QWidget *window)
    : FuzzyPopup(window)
    , m_git(new GitBranches(this))
{
    field()->setPlaceholderText(tr("Branche"));
    // Après le filtrage de FuzzyPopup : la ligne de création suit la saisie.
    connect(field(), &QLineEdit::textChanged, this, &BranchSelector::updateItems);
    connect(m_git, &GitBranches::listed, this, &BranchSelector::onListed);
    connect(m_git, &GitBranches::switched, this, &BranchSelector::onSwitched);
}

void BranchSelector::toggle(const QString &topLevel)
{
    if (isOpen()) {
        dismiss();
        return;
    }
    if (topLevel.isEmpty())
        return;
    m_git->setDir(topLevel);
    m_branches.clear();
    m_current.clear();
    m_createItem = -1;
    setItems({});
    setStatus(tr("Lecture des branches…"));
    popup();
    m_git->list();
}

void BranchSelector::onListed(const QList<GitBranches::Branch> &branches)
{
    // Actuelle en tête, puis l'ordre de git (locales, puis distantes).
    m_branches = branches;
    std::stable_partition(m_branches.begin(), m_branches.end(),
                          [](const GitBranches::Branch &b) { return b.current; });
    m_current.clear();
    if (!m_branches.isEmpty() && m_branches.first().current)
        m_current = m_branches.first().name;
    setStatus(m_branches.isEmpty() ? tr("Aucune branche : tape un nom pour en créer une") : QString());
    updateItems();
}

void BranchSelector::updateItems()
{
    QList<Item> items;
    for (const GitBranches::Branch &b : std::as_const(m_branches)) {
        const QString detail = b.remote ? tr("distante") : b.upstream;
        items << Item{b.name, detail, b.current ? tr("actuelle") : QString()};
    }
    // Ligne de création : un nom tapé qui n'est pas déjà une branche locale.
    const QString name = field()->text().trimmed();
    const bool exists = std::any_of(m_branches.cbegin(), m_branches.cend(), [&name](const GitBranches::Branch &b) {
        return !b.remote && b.name == name;
    });
    m_createItem = -1;
    if (!name.isEmpty() && !exists && !m_git->isRunning()) {
        m_createItem = int(items.size());
        items << Item{tr("Créer la branche « %1 »").arg(name),
                      m_current.isEmpty() ? tr("depuis HEAD") : tr("depuis %1").arg(m_current), QString()};
    }
    setItems(items);
}

QList<FuzzyPopup::Row> BranchSelector::filter(const QString &query) const
{
    QList<Row> rows = FuzzyPopup::filter(query);
    // La ligne de création n'est pas classée : toujours en dernier.
    rows.removeIf([this](const Row &row) { return row.item == m_createItem; });
    if (m_createItem >= 0 && m_createItem < items().size())
        rows << Row{m_createItem, 0.0, {}, {}};
    return rows;
}

void BranchSelector::accept(int item)
{
    if (item == m_createItem && item >= 0) {
        m_target = field()->text().trimmed();
        m_git->create(m_target);
        return;
    }
    if (item < 0 || item >= m_branches.size())
        return;
    const GitBranches::Branch &branch = m_branches.at(item);
    if (branch.current)
        return;
    // Distante « origin/x » : git crée la branche locale « x ».
    m_target = branch.remote ? branch.name.section(QLatin1Char('/'), 1) : branch.name;
    m_git->switchTo(branch);
}

void BranchSelector::onSwitched(bool ok, const QString &error)
{
    if (!ok) {
        Q_EMIT message(tr("Branche non changée : %1").arg(error));
        return;
    }
    Q_EMIT message(tr("Branche %1").arg(m_target));
    Q_EMIT switched();
}
